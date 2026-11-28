#include "PassBuffer.h"

#include <ffglex/FFGLScopedFBOBinding.h>

using namespace ffglex;

namespace pilot
{
PassBuffer::~PassBuffer()
{
	//Nothing GL can be done here -- a destructor may well run without a current
	//context. DeInitGL is where the release happens; this is only a reminder
	//that it has to.
}

bool PassBuffer::Ensure( GLsizei requestedWidth, GLsizei requestedHeight, GLint format )
{
	if( requestedWidth <= 0 || requestedHeight <= 0 )
		return false;

	if( fboID != 0 && width == requestedWidth && height == requestedHeight && internalColorFormat == format )
		return true;

	Destroy();

	if( !InitialiseColourOnly( requestedWidth, requestedHeight, format ) )
		return false;

	//A freshly allocated framebuffer's contents are undefined: whatever texture
	//memory the driver handed back. Pilot's passes cover their whole buffer
	//every frame and none reads its own previous output, so nothing should ever
	//show it; cleared anyway, so a pass that stopped covering its buffer would
	//show transparent black rather than somebody else's pixels. The clear colour
	//set here is the host's, and HostGLState (Pilot.cpp) puts it back.
	GLint previousFBO = 0;
	GLint previousViewport[ 4 ] = { 0, 0, 0, 0 };
	glGetIntegerv( GL_FRAMEBUFFER_BINDING, &previousFBO );
	glGetIntegerv( GL_VIEWPORT, previousViewport );

	glBindFramebuffer( GL_FRAMEBUFFER, fboID );
	glViewport( 0, 0, width, height );
	glClearColor( 0.0f, 0.0f, 0.0f, 0.0f );
	glClear( GL_COLOR_BUFFER_BIT );

	glBindFramebuffer( GL_FRAMEBUFFER, previousFBO );
	glViewport( previousViewport[ 0 ], previousViewport[ 1 ], previousViewport[ 2 ], previousViewport[ 3 ] );

	return true;
}

bool PassBuffer::InitialiseColourOnly( GLsizei requestedWidth, GLsizei requestedHeight, GLint format )
{
	//FFGLFBO::Initialise() step for step, less GenerateDepthBuffer() and its
	//attachment. depthBufferID stays 0, so Release() has no renderbuffer to
	//delete either.
	width               = requestedWidth;
	height              = requestedHeight;
	internalColorFormat = format;

	if( !GenerateFBO() || !GenerateColorTexture() )
	{
		Destroy();
		return false;
	}

	GLenum status = 0;
	{
		ScopedFBOBinding framebufferBinding( fboID, ScopedFBOBinding::RB_REVERT );
		glFramebufferTexture2D( GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, colorTextureID, 0 );
		status = glCheckFramebufferStatus( GL_FRAMEBUFFER );
	}

	if( status != GL_FRAMEBUFFER_COMPLETE )
	{
		Destroy();
		return false;
	}

	return true;
}

void PassBuffer::Destroy()
{
	//The SDK's Release() leaves this behind. Delete it first, then let the base
	//class deal with the framebuffer.
	if( colorTextureID != 0 )
	{
		glDeleteTextures( 1, &colorTextureID );
		colorTextureID = 0;
	}

	Release();
}

} // namespace pilot
