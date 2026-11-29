# pilot

A ZX Spectrum tape loader as an FFGL **effect** for Resolume Arena/Avenue, and as an
OpenFX effect **and transition** for Resolve/Vegas/Nuke/Natron (`Pilot.ofx.bundle`,
CPU render, macOS universal / Win64 / Linux x86_64). C++/GLSL, CMake MODULE →
universal `.bundle` (macOS) + Windows `.dll`. MIT. Public at
github.com/stoatworks-labs/pilot; first released at v0.1.0 on 2026-09-23, v0.2.0
adds the OpenFX build, and v0.2.1 hands the host's GL state back, stops starting a
shell at load and puts six presets in Resolume's own menu. 19 parameters
(14 controls + a five-entry About block). User guide: `docs/USER-GUIDE.md` (the only
copy anyone edits), rendered to `docs/USER-GUIDE.pdf` and
https://stoatworks-labs.com/software/pilot/guide/ by the website's `build_guides.py`.

Read `AGENTS.md` before changing the address order, the attribute pass or anything
in `Loader.cpp`.

## Commands (CMake)
- Configure: `cmake -B build -DCMAKE_BUILD_TYPE=Release`
- Fast dev build: add `-DCMAKE_OSX_ARCHITECTURES=arm64`
- Build: `cmake --build build`
- Install into Arena: `cmake --install build`
- OpenFX plugin: `build/Pilot.ofx.bundle` (copy to `/Library/OFX/Plugins` by hand);
  `-DBUILD_OFX=OFF` skips it, `-DPILOT_BUILD_FFGL=OFF` builds it alone (no submodule,
  no GLEW, no GL — the Linux job)
- Render a frame offline: `./build/pttest --out /tmp/f.png --size 1920x1080`
- Set anything by name: `--set "Progress=0.6" --set "Type=2" --set "Baud=0.8"`
- List parameters: `./build/pttest --list`
- Other pictures: `--flat 0` (uniform), `--quads` (four flat quadrants, for probes)
- Film: `ffmpeg ... -f rawvideo -pix_fmt rgba - | ./build/pttest --pipe --size 1920x1080 --fps 30 --script cues.txt | ffmpeg -f rawvideo -pix_fmt rgba -s 1920x1080 -i - out.mp4`
- `--pipe --repeat N`: every frame drawn N times at the same time, as Resolume
  draws an instant for the preview, the output and the thumbnails (GPU path only;
  `--via-cpu` ignores it)

## Verify
- Everything: `tools/verify.sh` (fresh **universal** Release build + every check, ~12 s)
- Eleven check groups that need **no GL context at all**:
  - `./build/pttest --agree` — the bit layout against the nested loop, all 6144, bitwise
  - `./build/pttest --order` — the revealed set is exactly the first n addresses
  - `./build/pttest --thirds` — the interleave is present, thirds in order
  - `./build/pttest --attributes` — no colour before 6144 bytes
  - `./build/pttest --border` — the stripe period is the byte period, at two rasters
  - `./build/pttest --error` — blocks before a failure, against 1/r, 20000 draws
  - `./build/pttest --message` — the sweep's pinned Message On context still fails a block
  - `./build/pttest --clock` — the border survives a six-day host clock
  - `./build/pttest --names` — nothing the host will silently truncate, and every
    name its own Arena address (lowered, spaces out), none of them `Opacity`
  - `./build/pttest --diag` — the constructor takes microseconds and touches no
    disk, and the log lands in a folder with a quote in its path. **On its own**:
    it must be the first thing in its process to construct the plugin
  - `./build/pttest --negative` — break the model ten ways; `--agree`, `--order`,
    `--thirds`, `--border` and `--error` must each notice
- Two that rasterise, each at **1920x1080 and 640x480**:
  - `./build/pttest --reveal` — the rendered frame against the order table
  - `./build/pttest --pixels` — attributes, border and message
- What a host does (verify.sh's "host" step):
  - `--pipe --repeat 3` against `--repeat 1`: two takes (Clip time ×4 with errors,
    Beat) byte-identical when each frame is drawn three times
  - `./build/pttest --glstate` — 21 items of an odd host GL state handed back after
    InitGL and two frames, and the frame under it the frame a clean state gets
  - `./build/pttest --alpha` — opaque at Mix 1 over a clear clip, valid
    premultiplied colour at Mix 0.5, the clip back at Mix 0
- `./build/pttest --bench` — 720p, 1080p, 4K
- The OpenFX build's renderer (`source/Render.cpp`) against the GPU:
  - `./build/pttest --cpu` — the card at 1920x1080 and 640x480 and ofxprobe's ramp,
    stage by stage (raster bytes, cells, frame); every pixel that differs by more
    than one level must be a tie (a decision on its edge, shown to be) or a raster
    rounding, or it fails
  - `PTTEST_SOFTWARE=1 ./build/pttest --cpu` — the same on Apple's software
    renderer, which is what CI's GPU-less runner gets; it needs ties the M4 does not
  - `./build/pttest --transition` — `render::Transition` against the transition the
    GPU's own Paper/Black frames imply, six positions × two Mix (Ends = Cut); then
    Ends = Fade against Cut: exact ends, the ramps' crossfade, the middle
  - `./build/pttest --cpu-bench` — its cost, threaded and not
  - `./build/pttest --pipe --via-cpu ...` — `--pipe` through Render.cpp instead
- `python3 tools/sweep.py` — no dead controls (`--size WxH`, `--frames N`)
- `python3 demo/tools/check_shaders.py` — the browser demo still runs the plugin's GLSL
- verify.sh's "Arena presets" step: `presets/arena/**.xml` is what
  `presets/arena.json` builds to (skipped on a machine without the
  stoatworks-backend kit)

## Notes
- **One frame's CPU decisions live in `Frame.cpp`** (`frame::Prepare`: the byte count,
  border phase and colours, inset, power-on attribute, message) and so do the
  controls' defaults (`frame::HostValues`). `Pilot.cpp` and the OpenFX plugin both
  call it. Change a uniform there, never inline in `ProcessOpenGL`.
- **The three shaders are mirrored in `Render.cpp`**, marked `//= mirrored:` on both
  sides (outside the GLSL raw strings, because `demo/plugin.js` carries those
  character for character). Edit both, then run `pttest --cpu --transition`.
- **The transition has Ends** (OpenFX only, transition context only): `ends` Fade
  (default) / Cut, `endLength` 0..0.5 (0.15). Fade starts on exactly SourceFrom and
  ends on exactly SourceTo at T = 0 and 1; Cut is the raw load. Resolve never asks
  for 0 or 1 — it sends T = (n + 0.5) / N — so there the end frames are ~5% into
  their ramps (24 frames, L 0.15) and the edit cuts to the clean clip (AGENTS.md
  §9). `render::TransitionProgress` and `render::EffectStrength`; the filter never
  sees them. Names match lenticular's.
- **Never read a host property unguarded in the OpenFX plugin.** Resolve's Fusion
  page reports no frame rate on its clips (only on the effect) and the Support
  library throws on the read; `framesPerSecond()` tries the output clip, the
  inputs, then the effect, each in its own try/catch, and falls back to 24 only
  where a host reports none.
- `OFXPROBE=<an ofxprobe with --context> tools/verify.sh` also renders the
  transition through the host; the stock probe skips that step.
- **The RGBA16F threshold is rounded toward zero** in `render::Half`, because the M4
  Max's GL does exactly that (`pttest --cpu` reads the GPU's cells back). OpenGL
  leaves it to the implementation; the check accepts one half-float step up too.
- **The address order is the plugin.** It exists twice — `zx::ScreenIndex` (the bit
  layout) and `zx::ScreenOrder` (a nested loop) — and `--agree` proves they agree.
  A third copy lives in the compose shader; `--reveal` binds it to the other two by
  rendering. Change one, run all three.
- **Everything about *where the load has got to* is computed on the CPU**, in
  `Loader.cpp`, once per frame, and handed to the shader as a byte count and a
  phase. That is what lets eleven of the seventeen check groups run with no GL.
- **`HostGLState` (Pilot.cpp) wraps InitGL, ProcessOpenGL and `PassesForTest`.**
  It saves the framebuffers, viewport, program, vertex array, array buffer,
  texture units 0-3 plus whichever unit the host had active, the clear colour and
  the pixel alignments, and puts them back on every way out; the SDK's `Scoped*`
  helpers set a binding to 0 instead. It also draws with blending, depth, scissor
  and face culling off: the SDK's quad winds clockwise, so a host that leaves
  culling on would get nothing drawn. Anything new that binds or sets GL state
  must be inside one, and `pttest --glstate` must still pass.
- **The constructor must take microseconds and touch no disk.** Arena constructs
  every plugin at its startup scan, and 7.29 builds the next instance on one
  thread while it tears the last down on another. So no `diag::init()` there: the
  log is opened by the first line logged (InitGL's GL strings), with mkdir(2), not
  a shell. `pttest --diag` times it. The one exception is the preset installer
  (below): in Resolume it writes once per process, at the scan's first
  constructor, which has no instance being torn down beside it.
- **Arena presets**: `presets/arena.json` (six presets; `keep`: Opacity, Progress,
  Mix) → `arena_presets.py build .` (in stoatworks-backend/resolume-presets) →
  committed `presets/arena/**.xml`, compiled in by `cmake/ArenaPresets.cmake`
  (each XML is a configure dependency, so the next build reconfigures).
  `source/ArenaPresets.*` and `cmake/ArenaPresets.cmake` are vendored: fix them in
  the backend, then its `sync.sh`. `installBundled()` is the last thing the
  constructor does, once per process, and nothing outside Arena and Avenue. FFGL
  build only; the OpenFX build has no presets.
- **`Baud` does not drive the reveal in Manual mode.** It sets the border's stripe
  rate and the Clip time period. Locking the reveal to it would make a 6912-byte
  load take 37 seconds and the effect useless as a transition. See AGENTS.md.
- **Time is double throughout.** Resolume's clock is milliseconds since the
  composition opened; a float resolves only ~0.03 s past 5e8. What reaches the
  shader is the border phase reduced to [0, 2), which is small at any uptime.
- **Two y-flips, and only two.** The raster and attribute buffers are stored
  bottom-up like every GL texture; the compose pass reads them with `191 - py` and
  `23 - cy` because the display file is addressed from the top. Nothing else flips.
- **GLSL `%` and `/` are undefined on negative operands.** The border's parity is a
  `& 1` on a value that cannot go negative, not a modulo.
- **Reserved GLSL words**: `layout`, `flat`, `active`, `filter`, `input`, `output`,
  `sample`, `common`, `half`, `patch`. The half-cycle local is `halfCycle`.
- **Randomness is integer hashing** (PCG output mix, `load::HashInt`), never
  `fract(sin(...))` — the error rate must not be a property of somebody's libm.
- `SetParamInfo` clamps a STANDARD default into 0..1, so every ranged parameter is
  0..1 and the conversions live in `Controls.h`. Whole numbers are OPTION.
- Override `SetTextParameter` to return FF_SUCCESS for the About block, or no host
  can instantiate the plugin at all.
- `pilot_core` is an OBJECT library, not STATIC — the plugin registers itself from a
  file-scope constructor nothing references by name. `pilot_model` (everything with
  no GL) is a second OBJECT library, and every final target names BOTH: an OBJECT
  library's objects do not travel through another OBJECT library.
- In `pttest`, a bare `render( ... )` outside the anonymous namespace is ambiguous
  with the `pilot::render` namespace (`using namespace pilot`). Inside it, fine.
- macOS build must be universal. Verify with `lipo`, never the build log.
- FFGL id is `PT01`; the display name is `SW Pilot`.

## CI and registration
- `ci.yml` runs on GitHub's macOS runner, which has no GPU; the harness falls back
  to Apple's software renderer. Ten of the eleven model checks (all but
  `--diag`), `--reveal`, `--pixels` and the sweep at 320×180 all passed there.
  It doesn't run 0.2.1's `--diag`, `--glstate`, `--alpha` or repeat-draw checks.
- `ci.yml` also runs `--cpu` and `--transition` there, checks the OpenFX bundle, and
  builds the OpenFX plugin on Windows with `PILOT_BUILD_FFGL=OFF` (no vcpkg).
- `release.yml` compiles the Windows x64 DLL with MSVC, and the OpenFX plugin for
  macOS, Windows and Linux (`linux-ofx` on AlmaLinux 8 for glibc 2.28, `linux-load`
  dlopens it on Rocky 8) as `pilot-ofx-<platform>.zip`.
- Registered in the website's `projects.json` and stoatworks-backend's sync
  scripts. `StoatworksAbout.h` is GENERATED by `sync-about.py` and
  `ATTRIBUTIONS.md` by `sync-attributions.py` — never edit either by hand.

## Not done yet
- On macOS, v0.2.1 has been in Arena 7.29 (M4 Max, a local build) only through
  Arena's REST API: all six presets are listed and recall exactly, drawn on a
  still test card. How the controls look in the inspector isn't recorded.
  In Resolume Arena 7.27.1 on software rendering, v0.2.1 passes the fleet's Arena gate: it loads, draws and stays up, 13 controls change the picture (1 once the control it depends on is set), and all 6 presets are listed and recall exactly. Type and Baud were inconclusive there: with the picture moving on its own at the gate's 320x240, it couldn't tell their change from the motion. On Windows, a CI build of v0.1.0 passed Resolume Arena 7.27.1's gate on llvmpipe on 2026-09-23, 9 of 9 (see README Status).
- The universal build has never run on an Intel Mac.
- The OpenFX build has been in one real host: DaVinci Resolve Studio 21.1 on macOS
  (2026-10-04). As a Fusion tool it is byte-identical to the test host at 24 fps
  (an earlier build, reading a clip's frame rate unguarded, failed there); as an
  Edit-page transition it plays in the right order with both fades. Never tried as
  an Edit/Color-page effect, and never in Vegas, Nuke or Natron. The Windows and
  Linux OpenFX builds have never rendered a frame.
- Render cost figures are macOS-only.

## Browser demo

`demo/` is the page at **pilot-demo.stoatworks-labs.com**: the plugin's own
shaders, copied across unedited, plus a hand port of the whole CPU chain —
`Loader.cpp`, `Machines.cpp`, `Controls.h`, the palette and
`effectiveProgress()`. The kit in `demo/vendor/` is vendored from
`infrastructure/stoatworks-backend/resolume-demo/` by its `sync.sh` — fix a kit
bug THERE, never here. There is no build step; `cf-run npx wrangler deploy` from
the repo root uploads `demo/` as it stands, and the page is verified by content
rather than by status code. `AGENTS.md` §8 has what the page leaves out and why.

## Diagnostics

`source/Diag.{h,cpp}` — log file only, no crash handler (this runs inside Resolume).

    ~/Library/Logs/pilot/pilot.YYYY-MM-DD.log

The log is opened, and `plugin loaded build=` written, by the first line anything
logs: InitGL's GL strings, or in Resolume the preset installer's one line, which
it writes at the plugin scan when it has work to do (first run, a release that
changes the set, a missing `SW Pilot` folder) or is switched off. A process where
Arena only scanned the plugin, with the presets already in place, writes no log
at all. `NESOLUME_LOG_DIR` overrides the folder (the name is nesolume's, carried
over; `pttest --diag` sets it).
