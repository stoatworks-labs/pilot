#include "Diag.h"

#include <cstdlib>
#include <ctime>
#include <fstream>
#include <mutex>

#if defined( _WIN32 )
	#include <windows.h>
#else
	#include <sys/stat.h>
#endif

namespace pilot::diag
{
namespace
{
constexpr const char* kAppName = "pilot";

std::mutex g_mutex;
std::string g_path;
bool g_opened = false;

std::string environmentVariable( const char* name )
{
	const char* value = std::getenv( name );
	return value ? std::string( value ) : std::string();
}

std::string homeDirectory()
{
#if defined( _WIN32 )
	std::string local = environmentVariable( "LOCALAPPDATA" );
	if( !local.empty() )
		return local;
	return environmentVariable( "USERPROFILE" );
#else
	return environmentVariable( "HOME" );
#endif
}

/// Same locations the rest of the fleet uses, so one folder holds everything.
std::string logDirectory()
{
	const std::string override_ = environmentVariable( "NESOLUME_LOG_DIR" );
	if( !override_.empty() )
		return override_;

	const std::string home = homeDirectory();
#if defined( _WIN32 )
	return home + "\\" + kAppName + "\\logs";
#elif defined( __APPLE__ )
	return home + "/Library/Logs/" + kAppName;
#else
	const std::string state = environmentVariable( "XDG_STATE_HOME" );
	return ( state.empty() ? home + "/.local/state" : state ) + "/" + kAppName + "/logs";
#endif
}

void createDirectories( const std::string& path )
{
#if defined( _WIN32 )
	std::string partial;
	for( char c : path )
	{
		partial += c;
		if( c == '\\' || c == '/' )
			CreateDirectoryA( partial.c_str(), nullptr );
	}
	CreateDirectoryA( path.c_str(), nullptr );
#else
	// mkdir(2) a component at a time, as the Windows branch does. This was
	// std::system( "mkdir -p '...'" ): a shell started from inside the host,
	// milliseconds of it, and a quote in the path either broke the command or
	// was eaten by it, so the log went to a different folder or nowhere. An
	// existing directory is EEXIST, which is ignored.
	std::string partial;
	for( char c : path )
	{
		if( c == '/' && !partial.empty() )
			(void)::mkdir( partial.c_str(), 0755 );
		partial += c;
	}
	(void)::mkdir( path.c_str(), 0755 );
#endif
}

std::string timestamp( const char* format )
{
	const std::time_t now = std::time( nullptr );
	std::tm local {};
#if defined( _WIN32 )
	localtime_s( &local, &now );
#else
	localtime_r( &now, &local );
#endif
	char buffer[ 64 ] {};
	std::strftime( buffer, sizeof( buffer ), format, &local );
	return buffer;
}

/// One line onto the end of the file. The caller holds the mutex.
void append( const char* level, const std::string& message )
{
	// Opened and closed per line rather than held open. An effect logs a
	// handful of lines per session, and a plugin holding a file handle open
	// for the life of the host is a worse trade than the open() cost. It also
	// means nothing is buffered when the host exits.
	std::ofstream file( g_path, std::ios::app );
	if( !file )
		return;
	file << timestamp( "%Y-%m-%dT%H:%M:%S" ) << " " << level << " " << kAppName << ": " << message
		 << std::endl;
}

/// Decide the path, make the folder and write the build line -- once per
/// process, from the first line anybody logs. The caller holds the mutex.
///
/// Not from the constructor: Arena constructs every plugin at its startup
/// scan, and 7.29 builds the next instance on one thread while it tears the
/// last down on another, so a constructor has microseconds. The first line is
/// InitGL's GL strings, where there is time.
void openOnce()
{
	if( g_opened )
		return;
	g_opened = true;

	const std::string directory = logDirectory();
	createDirectories( directory );
#if defined( _WIN32 )
	g_path = directory + "\\" + kAppName + "." + timestamp( "%Y-%m-%d" ) + ".log";
#else
	g_path = directory + "/" + kAppName + "." + timestamp( "%Y-%m-%d" ) + ".log";
#endif
	append( "INFO ", std::string( "plugin loaded build=" ) + __DATE__ + " " + __TIME__ );
}

void write( const char* level, const std::string& message )
{
	std::lock_guard<std::mutex> lock( g_mutex );
	openOnce();
	append( level, message );
}
} // namespace

void init()
{
	std::lock_guard<std::mutex> lock( g_mutex );
	openOnce();
}

void info( const std::string& message )
{
	write( "INFO ", message );
}

void warn( const std::string& message )
{
	write( "WARN ", message );
}

void error( const std::string& message )
{
	write( "ERROR", message );
}

std::string logPath()
{
	std::lock_guard<std::mutex> lock( g_mutex );
	return g_path;
}

} // namespace pilot::diag
