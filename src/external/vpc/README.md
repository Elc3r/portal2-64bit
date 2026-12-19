# VPC on macOS

Run the bootstrap wrapper from the source repository root:

```sh
./devtools/bin/vpc /help
```

It builds the standalone VPC executable using the installed Xcode macOS SDK,
then runs it with the supplied arguments. On Apple Silicon the generator is a
native ARM64 executable; it does not require Rosetta. Intermediate files live
under `external/vpc/utils/vpc/obj`. Set `VPC_JOBS` to control build parallelism.

## Xcode generation

The existing `/osx64` target describes **x86-64 engine projects**, regardless of
the architecture of the machine running VPC. For example:

```sh
./devtools/bin/vpc /osx64 +tier0 /mksln tier0_osx64 /nop4add
xcodebuild -list -project tier0_osx64.xcodeproj
xcodebuild -showBuildSettings -project tier0_osx64.xcodeproj -target tier0
```

This creates `tier0_osx64.xcodeproj` with Debug and Release configurations.
Shared defaults are in `devtools/{base,debug,release}.xcconfig`; they use the
installed macOS SDK and Apple's Clang directly. Generated projects and bootstrap
binaries are ignored by Git.

`unitlib/unitlib.cpp` has been restored from [`Elc3r/source-engine`](https://github.com/Elc3r/source-engine)
(HEAD `158e32ae`), using the existing Portal 2 unitlib header. Generation now
passes source-file validation without `/nocheckfiles`. Optional Perforce library
lookup messages do not prevent generation; automatic Perforce checkout during
Xcode builds is disabled by the shared configuration.

## Verified Intel tier0 build

On this Apple Silicon Mac with Xcode 27, both configurations build for x86-64:

```sh
mkdir -p lib/public/osx64
./devtools/bin/vpc /osx64 +tier0 /mksln tier0_osx64 /nop4add
xcodebuild -project tier0_osx64.xcodeproj -scheme tier0 \
  -configuration Release -derivedDataPath build/xcode-intel \
  -destination 'generic/platform=macOS' CODE_SIGNING_ALLOWED=NO build
python3 devtools/test_tier0_macos.py --configuration Release
```

Use `Debug` instead of `Release` in both commands for the debug build. Products
remain in `build/xcode-intel/Build/Products/{Debug,Release}`. The post-build step
also copies the selected configuration to `../game/bin/libtier0.dylib`. It runs
when switching configurations as well as when sources change.

The minimum deployment target is macOS 12, supported by the installed Xcode SDK.
Compiling for Intel does not require Rosetta; running the smoke test on Apple
Silicon does. The test exercises memory allocation, full-width pointer atomics,
64-bit CAS return values, recursive mutex contention, reader/writer locks,
CThread lifecycle and IDs, and timer calibration against elapsed wall time.
These are component tests, not a running Portal 2 engine.

## Verified Intel tier1 build

Generate a combined project containing tier0, the static tier1 library, and its
interfaces provider:

```sh
./devtools/bin/vpc /osx64 +tier0 +tier1 +interfaces /mksln tier1_osx64 /nop4add
xcodebuild -project tier1_osx64.xcodeproj -scheme All \
  -configuration Release -derivedDataPath build/xcode-intel \
  -destination 'generic/platform=macOS' CODE_SIGNING_ALLOWED=NO build
python3 devtools/test_tier1_macos.py --configuration Release
python3 devtools/test_tier0_macos.py --configuration Release
```

Both Debug and Release are verified; replace `Release` with `Debug` to build and
test that configuration. Xcode products are `libtier1.a`, `libinterfaces.a`, and
`libtier0.dylib`. The static archives are also published as `tier1.a` and
`interfaces.a` in `lib/public/osx64`, which is ignored by Git.

The tier1 test covers vector/map growth and lookup, fixed-memory and linked-list
handles, aligned external buffers, pointer-backed hash handles, large symbol
tables across memory pools, binary pointer buffering, Unicode conversion,
CRC32/MD5 reference values, console variables and queued commands, old/new bit
readers, LZSS round trips, CPU feature detection, and contended pointer arithmetic.
It uses the real interfaces library for the console code. KeyValues runtime
integration with the real vstdlib provider is covered by the vstdlib test below.

CRC fields remain 32 bits on LP64, while platforms whose `unsigned long` was
already 32 bits retain their original CRC typedef. Existing KeyValues/KVPacker
binary `TYPE_PTR` fields retain their legacy 32-bit wire format; they are not a
portable way to serialize arbitrary 64-bit addresses. CUtlBuffer's native binary
pointer read/write operations do preserve the full pointer width.

## Verified Intel vstdlib build

Generate the shared vstdlib library with its dependencies:

```sh
./devtools/bin/vpc /osx64 +tier0 +tier1 +interfaces +vstdlib /mksln vstdlib_osx64 /nop4add
xcodebuild -project vstdlib_osx64.xcodeproj -scheme All \
  -configuration Release -derivedDataPath build/xcode-intel \
  -destination 'generic/platform=macOS' CODE_SIGNING_ALLOWED=NO build
python3 devtools/test_vstdlib_macos.py --configuration Release
python3 devtools/test_tier1_macos.py --configuration Release
python3 devtools/test_tier0_macos.py --configuration Release
```

Both Debug and Release are verified under Rosetta on this Apple Silicon Mac.
Replace `Release` with `Debug` in the build and test commands for that configuration.
The Xcode product is `build/xcode-intel/Build/Products/Release/libvstdlib.dylib`;
the post-build step also publishes it to `../game/bin/libvstdlib.dylib` alongside
tier0. Run the Release build last to leave Release libraries in that directory.

The integration test loads the real vstdlib factory and tests KeyValues allocation,
copying, text parsing, binary/KVPacker round trips, 64-bit in-memory pointers and
integers, and concurrent symbol allocation. It also exercises deterministic random
numbers, all six Unicode conversion directions (including bounded and invalid
input), console registration and lookup, worker-thread jobs, queued event callbacks,
child-process output and exit status, and nested coroutines with overlapping stack
restoration, cancellation, and repeated thread-local cleanup. Use `--section` with
`keyvalues`, `random`, `cvar`, `jobs`, `events`, `processes`, or `coroutines` to isolate
a group. The test executable uses optimization in Release and debug symbols in Debug.

The port fixes pointer-sized registry handles, function-pointer callback casts,
POSIX iconv lengths/results, and coroutine stack capture and padding on x86-64.
Coroutine restoration and longjmp share a separate stack frame so Debug builds
can retain stack-protector checks while switching overlapping stacks.
Process utilities now wait for their own child PIDs without installing a global
SIGCHLD handler that consumes `popen` statuses, and return decoded exit codes.
The process integration test also exposed a bug in `CUtlString::Append`, which
now modifies its receiver instead of a temporary copy. These remain component tests; they do
not establish that the full engine can build or launch.

## Verified Intel mathlib build

Generate the static mathlib library with tier0, tier1, and interfaces:

```sh
./devtools/bin/vpc /osx64 +tier0 +tier1 +interfaces +mathlib /mksln mathlib_osx64 /nop4add
xcodebuild -project mathlib_osx64.xcodeproj -scheme All \
  -configuration Release -derivedDataPath build/xcode-intel \
  -destination 'generic/platform=macOS' CODE_SIGNING_ALLOWED=NO build
python3 devtools/test_mathlib_macos.py --configuration Release
```

Both Debug and Release are verified under Rosetta on this Apple Silicon Mac.
Replace `Release` with `Debug` to build and test that configuration. The product
is `build/xcode-intel/Build/Products/Release/libmathlib.a`, also published as
`lib/public/osx64/mathlib.a`. Both output locations are ignored by Git.

The optimized Release test and unoptimized Debug test cover vector normalization,
rigid and general matrix inversion, transform composition, Euler/quaternion
agreement and interpolation, polyhedron allocation, SSE trigonometry and masks,
four-lane transforms, scalar/SIMD box buoyancy, Cholesky and simplex solvers,
least-squares plane fitting, Halton and SIMD random sequences, Perlin noise,
sRGB transfers, expressions, half floats, and ICE round trips. Use `--section`
with `geometry`, `simd`, `solvers`, `sampling`, `utilities`, or `bounds` to isolate
a group. The bounds group places a 12-byte Vector immediately before a protected
page and checks that normalization, three-float SIMD loading, and FourVectors
packing do not read a fourth float.

Compatibility fixes preserve signed 32-bit SIMD mask bit patterns in C++11,
retain full-width addresses in the Debug quaternion alignment check, and supply
the missing POSIX `FastSinCos` entry point using the existing `SinCos` helper.
POSIX SSE normalization uses intrinsics so the compiler tracks register usage;
three-component loads and packing read only the three input floats. Tests also
exposed two existing functional bugs: Halton random access ignored its element
index, and the expression evaluator accepted a valid prefix of an incomplete
expression. Both now follow their public API, with trailing whitespace accepted.
The simplex test preserves the existing negated objective/tableau convention.

## Verified Intel filesystem and base libraries

Generate filesystem_stdio together with tier2, vpklib, and the previous libraries:

```sh
./devtools/bin/vpc /osx64 +tier0 +tier1 +interfaces +vstdlib +mathlib +tier2 +vpklib +filesystem_stdio /mksln filesystem_osx64 /nop4add
xcodebuild -project filesystem_osx64.xcodeproj -scheme All \
  -configuration Release -derivedDataPath build/xcode-intel \
  -destination 'generic/platform=macOS' CODE_SIGNING_ALLOWED=NO build
python3 devtools/test_filesystem_macos.py --configuration Release
```

Both Debug and Release are verified under Rosetta on this Apple Silicon Mac.
Replace `Release` with `Debug` to build and test that configuration. Products
include `filesystem_stdio.dylib`, `libtier2.a`, and `libvpklib.a` in
`build/xcode-intel/Build/Products/{Debug,Release}`. The DLL is also published to
`../game/bin/filesystem_stdio.dylib`; static archives go to
`lib/public/osx64/{tier2,vpklib}.a`. Run the Release build last to leave Release
products in the shared output directories. All build output locations are ignored.

The integration test requires the copied Portal 2 data at `../game/portal2`;
`--game '/path/to/Portal 2/portal2'` selects another installation. It independently
parses the original VPK v1 directory, reconstructs selected files from preload
bytes and archive chunks, checks their CRC32, and compares the engine's reads
byte for byte. Generated test archives live in a temporary directory, never in
the game installation. Tests cover loose files, chunked and directory-embedded
VPK content, empty files, partial reads, relative/end seeks and EOF, wildcard and
directory lookup, cached async handles and a worker-thread callback, archive
unmount/remount, ZIP_STORED pack mounting, and RIFF read/write adapters. They also
read the base game's gameinfo.txt and the VBSP/version header of sp_a1_intro1.bsp.
Gameinfo is compared by absolute path because normal game search paths also
mount DLC overrides. These tests read game assets without modifying them.

RIFF I/O uses `FileBinaryHandle_t` (`intp`) so pointer-valued file handles survive
on 64-bit platforms. The matching engine/soundsystem/soundcombiner implementations
are updated to that signature; the full engine and audio modules are not yet built.
This changes the RIFF C++ ABI on 64-bit platforms, so consumers must be rebuilt.
Other fixes keep async index-to-handle conversions full-width, use a 32-bit atomic
reference count on LP64, preserve the existing 32-bit datamap offset/size fields
with explicit conversions, and select Apple's OpenGL headers for OSX.

VPK seek now uses the current cursor for SEEK_CUR and permits the EOF position
for SEEK_END, including empty files. Removing all search paths destroys VPK stores
and clears cached directory names, closing retained archive handles. Explicit ZIP
mounting now initializes its path-ID record before using it. VPK wire layouts and
legacy file-size/offset limits are unchanged; VPK v2, compressed ZIP variants,
and complete engine startup are outside this component validation.

## Intel appframework application (Cocoa/OpenGL)

`appframework_demo` is a standalone macOS x86-64 application. It runs the real
`ValveCocoaMain` and `CAppSystemGroup`, creates a native 800x600 Cocoa window,
and renders an animated colored triangle through OpenGL. Close the window,
press Escape, or use Cmd+Q to exit. It runs without engine, inputsystem, Steam API
or game assets. The VPC build includes the already-ported filesystem libraries
for the optional lifecycle integration test below.

```sh
./devtools/bin/vpc /osx64 +tier0 +tier1 +interfaces +vstdlib +mathlib +tier2 +togl +appframework +appframework_demo +vpklib +filesystem_stdio /mksln appframework_osx64 /nop4add
xcodebuild -project appframework_osx64.xcodeproj -scheme All \
  -configuration Release -derivedDataPath build/xcode-intel \
  -destination 'generic/platform=macOS' CODE_SIGNING_ALLOWED=NO build
../game/bin/appframework_demo
```

Open `appframework_osx64.xcodeproj` in Xcode and choose the `appframework_demo`
scheme to run it there. VPC publishes the executable into `../game/bin` beside
its runtime libraries (`libtier0.dylib`, `libvstdlib.dylib`, `libtogl.dylib`). The
executable also lives in `build/xcode-intel/Build/Products/Release`. It resolves
its libraries relative to itself and can be started from any working directory.
Generated projects, build outputs and published binaries remain ignored.

Debug and Release are verified under Rosetta on this Apple M1 Max. Replace
`Release` with `Debug` to build and test that configuration. Running requires a
logged-in macOS desktop session; the engine target remains x86-64, not ARM64.

```sh
python3 devtools/test_appframework_window_macos.py --configuration Release
```

This runs the actual VPC-built application twice with `-smoke`, once quitting
through the native window close action and once through the native application
quit action. It checks that the window is visible, reads framebuffer pixels to
verify both the background and triangle, processes the quit event, then checks
that appframework shutdown released the window and OpenGL context. It has a
bounded timeout and needs neither Steam nor Portal 2 data. Without `-smoke` the
application keeps rendering until the user quits; `-help` describes the options.
The second run copies only the executable and its three runtime libraries into
a temporary directory, verifying that game assets and other modules are absent.

## Appframework lifecycle regression test

```sh
python3 devtools/test_appframework_macos.py --configuration Release
```

The optimized Release test and unoptimized Debug test cover `AppMain`, command
line initialization, dependency sorting, forward Connect/Init and reverse
Shutdown/Disconnect ordering, exit-code propagation, failed Create/Connect/PreInit/
Init/PostInit cleanup, the separate Startup/Shutdown API, and restoration of the
parent factory after a nested group exits. It also loads actual vstdlib and
filesystem modules, reads gameinfo.txt and a Portal 2 VPK member, then unloads the
modules. This part requires the previously prepared `../game/portal2` assets;
`--game '/path/to/Portal 2/portal2'` overrides that location. Startup/shutdown is
repeated to exercise cleanup. The two expected startup failure messages cover
deliberate Connect and Init failures.

The Cocoa port uses SDK-compatible mouse delta and OS-version types, an opaque
NSWindow handle on 64-bit builds, an explicitly attached OpenGL drawable,
working context activation and shared-context creation, and balanced ownership
of windows, views, delegates and pixel formats. Native close requests become
application quit events; shutdown closes the window and releases its context.
Display queries preserve the default-display convention and avoid LP64 writes
into 32-bit outputs. TOGL keeps COM integers 32-bit and preserves pointer width
for shader handles, pseudo index buffers and the CGL context cookie.

AppSystemGroup accepts the documented NULL-terminated AddSystems list, unwinds
already-connected systems if a later Connect fails, restores the parent factory
after Shutdown, and safely answers factory requests when no group is active.

The delivered scope is the standalone window/OpenGL application. Porting the
Portal 2 engine, Steam integration, full input/device support and fullscreen
behavior are separate work.

## Verified Intel tier3 build

```sh
./devtools/bin/vpc /osx64 +tier0 +tier1 +interfaces +vstdlib +mathlib +tier2 +tier3 /mksln tier3_osx64 /nop4add
xcodebuild -project tier3_osx64.xcodeproj -scheme All \
  -configuration Release -derivedDataPath build/xcode-intel \
  -destination 'generic/platform=macOS' CODE_SIGNING_ALLOWED=NO build
python3 devtools/test_tier3_macos.py --configuration Release
```

Debug and Release are verified under Rosetta on this Apple Silicon Mac. Replace
`Release` with `Debug` to build and test that configuration. The archive is
`build/xcode-intel/Build/Products/Release/libtier3.a`, also published as
`lib/public/osx64/tier3.a`. Projects, archives and test executables stay ignored.
No Steam runtime, game data, engine or graphical session is needed for this test.

The 64-bit build fix converts an encoded model handle through `uintp` rather
than truncating a pointer to `int`. `MDLHandle_t` remains a 16-bit index. Scene
token processing now reports EOF correctly, handles NULL and empty buffers,
and avoids reading beyond an unterminated quoted string. Quoted and unquoted
tokens are limited to 1023 bytes while the input advances past the entire token;
this prevents overwriting the token buffer and preserves the next token.
The existing behavior of ignoring `GetToken`'s `crossline` argument is unchanged.

The test links the actual tier3 archive and the existing shared `public/studio.cpp`
implementation, without replacement studio/model functions. It covers scene
punctuation, comments, quoted strings, same-line token availability, repeated EOF,
NULL/empty inputs, unterminated quotes, and 1023/1024/4096-byte tokens. It also
checks encoded handles, unavailable-model bounding-box/radius/sphere fallbacks,
default CMDL construction/destruction, and CTier3AppSystem startup, cvar
registration, shutdown and disconnection using a real vstdlib module.

`ConnectTier3Libraries` and `DisconnectTier3Libraries` are empty in this source
version; CTier3AppSystem still connects the lower tiers. Full model rendering,
bone setup and choreography event execution require model-cache, studio-render
and animation/choreography implementations supplied by later consumers. Those
paths are compiled into tier3 but are not claimed as runtime-verified here.

## Verified Intel inputsystem build

Inputsystem retains its Steamworks dependency. The original Steam API binary
in this source tree is i386-only; prepare a compatible x86-64 runtime before
linking. On this machine the installed Half-Life 2 runtime supplies that slice
and the legacy exports this source uses:

```sh
python3 devtools/setup_macos_runtime.py --steam-api \
  "$HOME/Library/Application Support/Steam/steamapps/common/Half-Life 2/bin/libsteam_api.dylib"
./devtools/bin/vpc /osx64 +tier0 +tier1 +interfaces +vstdlib +mathlib +tier2 +togl +appframework +inputsystem /mksln inputsystem_osx64 /nop4add
xcodebuild -project inputsystem_osx64.xcodeproj -scheme All \
  -configuration Release -derivedDataPath build/xcode-intel \
  -destination 'generic/platform=macOS' CODE_SIGNING_ALLOWED=NO build
python3 devtools/test_inputsystem_macos.py --configuration Release
```

Debug and Release are verified under Rosetta on this Apple Silicon Mac. Replace
`Release` with `Debug` to build and test that configuration. The product is
`build/xcode-intel/Build/Products/Release/inputsystem.dylib`, also published to
`../game/bin/inputsystem.dylib`. Projects, products and copied runtimes stay ignored.

The setup helper checks the x86-64 architecture and required legacy Steam API
exports. It copies the source binary unchanged to `lib/public/osx64`, `../game/bin`
and both Xcode products directories, and prints its SHA256. A compatible runtime
from a local Steamworks SDK can be supplied instead. The verified source hash is
`1e7e029ac92c3221cc205acbe9e3bbc56ff4eed966125595a2e09748a50eb909`.
The binary is neither downloaded nor added to Git. Export checks and loading the
module do not establish full Steam service/controller compatibility.

The integration test loads real inputsystem, input-stack and vstdlib interfaces
through appframework. It verifies clean connection failure without the Cocoa
provider, then runs the real `ValveCocoaMain` with a visible 640x480 window.
It checks native key-down/key-up dispatch, Unicode and button events, state reset,
poll counters, cursor coordinates with no material system, native mouse-move and
scroll adapters, complete user-event payloads and one-time delivery, input-context
priority, native quit-event forwarding, detachment and window shutdown. Events are
constructed inside the test and delivered to its own Cocoa window/view; it does
not post input globally or move the physical cursor. No game assets or engine are
needed. Running requires a logged-in macOS desktop session and uses `-nojoy`.

The port uses the SDK's integer HID cookie type and native Cocoa cursor queries
on x86-64. Queries use top-left content coordinates and can operate without a
material system; when one exists, its viewport provides the render dimensions.
Inputsystem now fails connection cleanly when its Cocoa provider is absent.
Cocoa mouse coordinates use the content size before the first rendered frame;
scaling applies only for valid render sizes and also handles a single changed
dimension. The renderer-dependent viewport scaling path is not runtime-tested.

Physical mouse-button devices, HID/ForceFeedback gamepads, Steam login/overlay
and Steam controllers are not hardware-verified. The existing macOS inputsystem
cursor-icon and mouse-capture methods remain unimplemented; this change does not
port those Windows-only implementations. Fullscreen behavior remains separate work.

## Verified Intel launcher and launcher_main build

Both targets build as x86-64 through VPC and Xcode, using the previously ported
base libraries and the compatible Steam API runtime described above:

```sh
./devtools/bin/vpc /osx64 +tier0 +tier1 +interfaces +vstdlib +mathlib +tier2 +tier3 +vpklib +filesystem_stdio +togl +appframework +inputsystem +launcher +launcher_main /mksln launcher_osx64 /nop4add
xcodebuild -project launcher_osx64.xcodeproj -scheme All \
  -configuration Release -derivedDataPath build/xcode-intel \
  -destination 'generic/platform=macOS' CODE_SIGNING_ALLOWED=NO build
python3 devtools/test_launcher_macos.py --configuration Release
```

Replace `Release` with `Debug` to build and test that configuration. Both have
been verified under Rosetta on this Apple Silicon Mac. Xcode products are in
`build/xcode-intel/Build/Products/{Debug,Release}`. VPC also publishes the
bootstrap as `../game/portal2_osx` and the launcher as `../game/bin/launcher.dylib`.
The bootstrap expects `bin/launcher.dylib` relative to its working directory;
launch the published executable from the game root:

```sh
cd ../game
./portal2_osx -game portal2 -windowed -novid -nojoy -dev -textmode
```

The bootstrap reports failure when the library or `LauncherMain` symbol cannot
be loaded. `LauncherMain` now propagates the final application return value,
including startup errors. The test first uses a small ABI fixture to check
missing/invalid libraries, a missing entry point, argument preservation (spaces,
an empty argument and UTF-8), and return codes 0 and 37. It then replaces the
fixture with the real launcher, tier0, vstdlib, TOGL, filesystem and Steam API
libraries in a temporary game-root layout. This actual startup reaches the
request for `engine.dylib` / `VCvarQuery001` and returns status 255 when the
engine is absent. No game assets are needed for this early failure test.

This verifies the bootstrap and the launcher's initial module-loading path.
Engine startup, a game window, rendering, restart cycles and Steam services
remain unverified. No engine implementation or game binaries are added here.
The real-launcher test requires a logged-in macOS desktop session for Cocoa.

## Verified Intel standalone ZIP reader

`public/xunzip.cpp` now converts POSIX file descriptors through a pointer-sized
integer and checks the result of `dup`, rather than the address of the function.
Regular-file checks use the result of `fstat`, and extraction to a filename
truncates previous contents. Extended ZIP timestamps are decoded as little-endian
32-bit seconds, independently of the host's `time_t` size. Extra-field lengths
use both bytes and timestamp reads reject incomplete fields.

With tier0 built, run the standalone regression test:

```sh
python3 devtools/test_xunzip_macos.py --configuration Debug
python3 devtools/test_xunzip_macos.py --configuration Release
```

Both configurations passed as x86-64 under Rosetta. The test compiles the actual
ZIP reader and checks filename, caller-owned descriptor and memory input;
byte-for-byte deflate output to memory, a filename and a caller-owned descriptor;
input descriptor duplication and output descriptor ownership; overwriting and
empty-file truncation; all three extended timestamps and extracted access/modify
times; invalid/closed descriptors; and rejection of malformed timestamp fields.
Fixtures and extracted files are temporary, and the test binary stays in the
ignored Xcode products directory. No engine build or game assets are required.

## Intel engine module build and load

Prepare the compatible local Steam API runtime as described above, then generate
the engine together with the static libraries it links:

```sh
./devtools/bin/vpc /osx64 +tier0 +tier1 +interfaces +vstdlib +mathlib +tier2 +tier3 +togl +appframework +bitmap +dmxloader +matsys_controls +videocfg +vtf +vgui_controls +bzip2 +jpeglib +engine /mksln engine_osx64 /nop4add
xcodebuild -project engine_osx64.xcodeproj -scheme All \
  -configuration Release -derivedDataPath build/xcode-intel \
  -destination 'generic/platform=macOS' CODE_SIGNING_ALLOWED=NO build
python3 devtools/test_engine_load_macos.py --configuration Release
```

Replace `Release` with `Debug` to build and test that configuration. The product
is `build/xcode-intel/Build/Products/{Debug,Release}/engine.dylib`, also published
to `../game/bin/engine.dylib`. Both configurations have been built and load-tested
under Rosetta on this Apple Silicon Mac. Newly built JPEG and bzip2 archives in
`lib/common/osx64` are ignored along with other build products.

Lightmap sorting and compaction preserve full addresses and compute sizes from
pointer differences. Displacement indexing, encoded property/cache indices and
audio alignment checks also use pointer-sized intermediate values. The linked
VTF, particle and DMX code has explicit conversions for its fixed-width fields;
DMX string/block size checks account for the 64-bit object layout.

VGUI panel handles and ListPanel user data now retain full pointers. All
consumers must be rebuilt from the same headers; existing 32-bit game modules
cannot be mixed with these x86-64 products. This does not port the separate
VGUI/material-system runtime modules or verify their UI behavior.

The load test copies the real engine and its tier0, vstdlib and Steam API
dependencies to a temporary directory, loads with `RTLD_NOW`, resolves
`VCvarQuery001` and `VENGINE_LAUNCHER_API_VERSION004`, checks an unknown interface,
and exits through normal module destructors. It does not initialize the engine,
Steam services, rendering or a map. Further launcher module integration is
covered by the provisional vphysics checks below.

## Provisional Intel vphysics with explicit Portal 2 stubs

This module is a temporary build/startup aid, not a fully compatible Portal 2
physics implementation. It uses the real legacy IVP solver, compiled against
this checkout's public interfaces. It does not use the incompatible CS:GO DLLs.
It prints `VPHYSICS BRINGUP` on load, and unsupported entry points report
`VPHYSICS BRINGUP STUB` on first invocation.

The source was imported from [`Elc3r/source-engine`](https://github.com/Elc3r/source-engine) at `158e32ae`
and its IVP submodule ([`nillerusr/source-physics`](https://github.com/nillerusr/source-physics)) at `4753347`. `devtools/vphysics_import.json` records full
commit IDs and original SHA256 hashes. The donor IVP checkout's existing local
`alloca.h` include is recorded there too. Original copyright notices are retained.
The original IVP sources build unchanged; wrapper changes adapt the Portal 2
headers, datamaps, utility APIs and missing interface methods.

```sh
./devtools/bin/vpc /osx64 +tier0 +tier1 +interfaces +vstdlib +mathlib +tier2 +havana_constraints +hk_base +hk_math +ivp_compactbuilder +ivp_physics +vphysics /mksln vphysics_osx64 /nop4add
xcodebuild -project vphysics_osx64.xcodeproj -scheme All \
  -configuration Release -derivedDataPath build/xcode-intel \
  -destination 'generic/platform=macOS' CODE_SIGNING_ALLOWED=NO build
python3 devtools/test_vphysics_macos.py --configuration Release
```

Replace `Release` with `Debug` for that configuration. Both build and pass the
solver smoke test as x86-64 under Rosetta. The module is published to
`../game/bin/vphysics.dylib`; static IVP/Havana/Havok libraries are published to
the ignored `lib/common/osx64` directory. No Steam runtime is needed by this
standalone physics test.

The test checks module lifecycle and interfaces, Portal 2 material field layout,
existing material-index save/restore operations, sphere free fall under gravity,
collision with a static floor, cleanup, and deterministic stub results.
With the previously built launcher/engine/inputsystem runtime available, add
`--launcher` to verify startup in a temporary game-root layout. The real launcher
loads vphysics and reaches the deliberately absent `materialsystem.dylib` /
`VMaterialSystem080` request. No game assets are required for these checks.

Known stubs are grouped beside their implementing classes and marked with the
macro in `vphysics/bringup_stubs.h`:

- Environment prediction/history, alternate gravity,
  forcing objects to sleep, and deferred destruction of collision models.
- Object prediction interfaces, alternate-gravity selection,
  collision hints, sphere-radius changes, optional welding and searching for
  new contacts. Existing contact rechecking remains active.
- Collision-radius queries and vcollide user-data allocation/free/checking.
  `TraceBoxAA` is now reconstructed separately as documented below.
- Portal 2 ragdoll collision/friction metadata parsing (the parser advances
  past unsupported blocks).

`SyncWith`, player `GetContactState` and `GetDeltaFrameTime` now use marked
reconstructions from the original i386 Portal 2 library, alongside `TraceBoxAA`.
Debug/Release real-IVP regressions and a Release autosave/portal/camera/map-transition
probe pass. See `vphysics/RECONSTRUCTION.md` for exact behavior, provenance and
verification limits; the remaining stub categories above are still unsupported.

Value stubs return zero/false/null; void stubs do nothing except initialize output
parameters where applicable. These are not functional replacements. In
particular, vcollide user-data allocation returns null and deferred collision
destruction does not free the model. Ragdoll, prediction, portal-specific physics,
savegame and full map/gameplay behavior are not validated and must not be inferred
from successful loading or the basic solver test.

## Intel material-system loading

The existing Portal 2 material-system sources now build as an x86-64 dylib.
No material-system stubs or replacement shader backend were added. The older
[`Elc3r/source-engine`](https://github.com/Elc3r/source-engine) port at `158e32ae` provided the reference for pointer-sized
occlusion-query conversions, queued vertex alignment and color-correction
handles. Material sorting compares complete addresses without truncating their
difference to an `int`.

```sh
./devtools/bin/vpc /osx64 +tier0 +tier1 +interfaces +vstdlib +mathlib +tier2 +bitmap +vtf +shaderlib +materialsystem /mksln materialsystem_osx64 /nop4add
xcodebuild -project materialsystem_osx64.xcodeproj -scheme All \
  -configuration Release -derivedDataPath build/xcode-intel \
  -destination 'generic/platform=macOS' CODE_SIGNING_ALLOWED=NO build
python3 devtools/test_materialsystem_macos.py --configuration Release
```

Replace `Release` with `Debug` for that configuration. The product is
`build/xcode-intel/Build/Products/{Debug,Release}/materialsystem.dylib`, also
published to `../game/bin/materialsystem.dylib`. The shaderlib static dependency
is built from this checkout too.

`ColorCorrectionHandle_t` now has pointer width because it encodes a filesystem
filename handle. Rebuild consumers of the public material-system interfaces
from the same headers; the existing engine has been rebuilt in both
configurations. Prebuilt modules using the old handle definition are incompatible.

Both configurations pass the load test under Rosetta. It loads the real dylib
with `RTLD_NOW`, checks `VMaterialSystem080`, `VMaterialSystemConfig004`,
`QueryInterface`, unknown-interface rejection and `Connect(nullptr)` rejection,
then exits through the module's actual destructors. It does not initialize a
shader API, render materials or exercise GPU queries and color correction.

With the previously built launcher, engine, inputsystem, provisional vphysics
and Steam API runtime available, add `--launcher`. The test stages those real
modules in a temporary game root and confirms that startup passes the material
system and stops at the deliberately absent `datacache.dylib` / `VDataCache003`.
No game assets are required. This checks module discovery and factory lookup;
the launcher's later connection/initialization phase still needs the remaining
modules, including the shader backend.

## Intel data-cache runtime

The Portal 2 data-cache module builds as an x86-64 dylib using its existing
sources and interfaces. No stubs were added. The older [`Elc3r/source-engine`](https://github.com/Elc3r/source-engine) port at
`158e32ae` provided the reference for pointer-sized async model-list indices,
alignment and the frame-lock sentinel. Resource-list handles still encode small
vector indices; their conversions now pass through a pointer-sized integer.
Studio byte-swapping uses full-width addresses for alignment and pointer
differences for animation-buffer offsets, retaining the file format's integer
offset fields.

```sh
./devtools/bin/vpc /osx64 +tier0 +tier1 +interfaces +vstdlib +mathlib +tier2 +tier3 +datacache /mksln datacache_osx64 /nop4add
xcodebuild -project datacache_osx64.xcodeproj -scheme All \
  -configuration Release -derivedDataPath build/xcode-intel \
  -destination 'generic/platform=macOS' CODE_SIGNING_ALLOWED=NO build
python3 devtools/test_datacache_macos.py --configuration Release
```

Replace `Release` with `Debug` for that configuration. The product is
`build/xcode-intel/Build/Products/{Debug,Release}/datacache.dylib`, also published
to `../game/bin/datacache.dylib`. Both configurations build and pass the runtime
test under Rosetta.

The test loads the real module with `RTLD_NOW` and checks `VDataCache003`,
`MDLCache004`, `VStudioDataCache005`, the multiple-inheritance interface pointers,
and the resource-access interface. It connects and initializes the shared cache
against the real vstdlib cvar service, checks distinct IDs with identical lower
32 bits, frame locking, normal locking, removal, flush notifications and empty
accounting, then shuts down and disconnects. It also checks resource-name
normalization, restricted access and the invalid-handle reset. The expected
denied-resource warning is part of that test.

Add `--launcher` when the earlier runtime modules and Steam API library are
available. The isolated temporary game root includes the real data cache;
launcher startup resolves all three requested cache interfaces and reaches the
deliberately absent `studiorender.dylib` / `VStudioRender026`. It needs no game
assets. Model loading, asynchronous model IO, studio byte-swapping and rendering
are not runtime-validated by this test, and the model-cache subsystem is not
initialized without its renderer/filesystem integration.

## Intel studio-renderer loading

The existing Portal 2 studio renderer builds as an x86-64 dylib without new
stubs. Decal-list handles preserve the pointer-sized indices used by
`CUtlFixedLinkedList`, following the older [`Elc3r/source-engine`](https://github.com/Elc3r/source-engine) port at `158e32ae`.
The Portal 2 array-drawing paths use the same conversions. Model face-count
statistics hash complete pointer values, and their unsigned counter fields
have explicit conversions in aggregate initialization.

The engine's world/displacement decal lists also preserve pointer-sized pool
indices in bucket heads, allocation results and drawing iterators, matching
the older port. Previously, activating a portal behind a security camera on
`sp_a1_intro6` could truncate a node address in `DecalSurfaceAdd` and crash while
rendering the wall decal. A Release replay from a copied autosave now passes
the portal placement, camera detachment and transition to `sp_a1_intro7`.
Debug and Release builds pass. A separate Steam-client IPC fault during process
shutdown remains outside this decal fix; the replay is not a clean-exit check.

```sh
./devtools/bin/vpc /osx64 +tier0 +tier1 +interfaces +vstdlib +mathlib +tier2 +tier3 +bitmap +studiorender /mksln studiorender_osx64 /nop4add
xcodebuild -project studiorender_osx64.xcodeproj -scheme All \
  -configuration Release -derivedDataPath build/xcode-intel \
  -destination 'generic/platform=macOS' CODE_SIGNING_ALLOWED=NO build
python3 devtools/test_studiorender_macos.py --configuration Release
```

Replace `Release` with `Debug` for that configuration. The product is
`build/xcode-intel/Build/Products/{Debug,Release}/studiorender.dylib`, also
published to `../game/bin/studiorender.dylib`. Both configurations build and pass
the load test under Rosetta.

The test loads the real dylib with `RTLD_NOW`, checks `VStudioRender026`,
`QueryInterface` and unknown-interface rejection, and confirms that connecting
to the real vstdlib cvar factory alone fails without the required material
system, hardware config and studio cache. The expected failed-connection message
is part of that test. It disconnects and exits through normal module destructors.
It does not initialize GPU resources, render models or exercise decals.

With the previously built runtime modules and Steam API library available, add
`--launcher`. The test stages them in a temporary game root and confirms that
the real launcher resolves the studio-renderer interface and proceeds to the
deliberately absent `soundemittersystem.dylib` / `VSoundEmitter003`. No game
assets or substitute rendering interfaces are used. Successful discovery does
not yet validate the launcher's later connection/initialization phase.

## Intel sound-emitter runtime

The existing Portal 2 sound-emitter system builds as an x86-64 dylib with the
earlier shared-library portability work. This stage requires no changes to its
implementation or VPC files and adds no stubs.

```sh
./devtools/bin/vpc /osx64 +tier0 +tier1 +interfaces +vstdlib +mathlib +tier2 +soundemittersystem /mksln soundemittersystem_osx64 /nop4add
xcodebuild -project soundemittersystem_osx64.xcodeproj -scheme All \
  -configuration Release -derivedDataPath build/xcode-intel \
  -destination 'generic/platform=macOS' CODE_SIGNING_ALLOWED=NO build
python3 devtools/test_soundemittersystem_macos.py --configuration Release
```

Replace `Release` with `Debug` for that configuration. The product is
`build/xcode-intel/Build/Products/{Debug,Release}/soundemittersystem.dylib`, also
published to `../game/bin/soundemittersystem.dylib`. Both configurations build
and pass the runtime checks under Rosetta. The tests also need the previously
built `filesystem_stdio.dylib` from the filesystem stage.

The test uses the real module, vstdlib cvar service and stdio filesystem in an
isolated temporary directory. It checks `VSoundEmitter003`, `QueryInterface`,
unknown-interface rejection, Connect/Init, and a synthetic sound manifest.
Script checks cover case-insensitive hashes, source filename handles, channel,
volume, pitch and sound level, single and multiple wave-name storage, actor
gender expansion, and shutdown clearing entries and hashes. No WAV files or
game assets are required; these checks resolve sound-script parameters and do
not decode or play audio.

With the previously built launcher/runtime modules and Steam API library
available, add `--launcher`. The test confirms that the real launcher resolves
the sound-emitter interface and proceeds to the deliberately absent
`vscript.dylib` / `VScriptManager009`. The launcher's later connection/init
phase, complete Portal 2 manifests, sound operators and audio playback remain
unverified by these checks.

## Intel VScript runtime

VScript builds as an x86-64 dylib with the existing Squirrel and Lua sources.
No language was disabled and no new stubs were added. Squirrel callbacks and
integer output arguments use `SQInteger`; values passed through the public
`ScriptVariant_t` integer API remain 32-bit. Native class lookup uses a
pointer-sized map key instead of truncating class descriptors into a 32-bit
hash key. Public function-pointer conversion templates account for pointer-sized
function addresses and member-function adjustment fields, retaining the existing
restriction to zero adjustment. Debugger headers are included before private
Squirrel macros can interfere with modern C++ headers.

Lua registry references remain integer IDs encoded in opaque `HSCRIPT` handles;
decoding now passes through `intp` before converting to the registry's `int`.
These are not native object addresses.

```sh
./devtools/bin/vpc /osx64 +tier0 +tier1 +interfaces +vstdlib +mathlib +vscript /mksln vscript_osx64 /nop4add
xcodebuild -project vscript_osx64.xcodeproj -scheme All \
  -configuration Release -derivedDataPath build/xcode-intel \
  -destination 'generic/platform=macOS' CODE_SIGNING_ALLOWED=NO build
python3 devtools/test_vscript_macos.py --configuration Release
```

Replace `Release` with `Debug` for that configuration. Both build and pass the
runtime tests under Rosetta. The product is
`build/xcode-intel/Build/Products/{Debug,Release}/vscript.dylib`, also published
to `../game/bin/vscript.dylib`. VPC generates `init_nut.h` from the existing
`init.nut` script; the generated header is ignored by git.

The test loads the real module with `RTLD_NOW`, checks `VScriptManager009` and
unknown-interface rejection, connects to the real vstdlib cvar service, and
initializes the manager. It creates and destroys both Squirrel and Lua VMs,
compiles and runs scripts, calls native random/string functions, reads and
releases numeric/string values, and calls script functions from C++. Squirrel
also registers a native C++ instance, retrieves its original pointer, invokes
its member function and removes the instance.

Lua's existing text and two-argument `Run` overloads are unimplemented; tests use
`CompileScript` and the supported three-argument `Run` path. Lua scopes and other
unfinished upstream methods were not filled in. Full game bindings, remote
debugging, VM serialization/savegames and nonzero member-pointer adjustments are
not validated by these checks.

With earlier launcher/runtime modules and the Steam API library available, add
`--launcher`. The test confirms that the real launcher resolves VScript and
reaches the deliberately absent `valve_avi.dylib` / `VBik001`. This build enables
the video interface before VGUI even when launched with `-novid`; discovery
still happens before the application's connection/init phase. No game assets
are needed for the isolated tests.

## Intel FFmpeg video module (IBik)

The macOS x86-64 `valve_avi` target now supplies the original Portal 2 `IBik` /
`VBik001` interface using real FFmpeg decoding. Its reference is the older
[`source-engine/video/video_bink`](https://github.com/nillerusr/source-engine/tree/cf44c39a/video/video_bink) implementation introduced in `cf44c39a`.
`devtools/valve_avi_ffmpeg_reference.json` records the reference repository and
file hashes. The newer `video_services` interfaces and manual YUV converter were
not imported: this adapter preserves Portal 2's API and uses libswscale for
actual frame strides and RGBA conversion.

```sh
python3 devtools/setup_ffmpeg_macos.py
./devtools/bin/vpc /osx64 +tier0 +tier1 +interfaces +vstdlib +mathlib +tier2 +tier3 +valve_avi /mksln valve_avi_osx64 /nop4add
xcodebuild -project valve_avi_osx64.xcodeproj -scheme All \
  -configuration Release -derivedDataPath build/xcode-intel \
  -destination 'generic/platform=macOS' CODE_SIGNING_ALLOWED=NO build
python3 devtools/test_valve_avi_macos.py --configuration Release --launcher --audio-output
```

Replace `Release` with `Debug` for that configuration. Both build and pass the
checks under Rosetta. The dylib is in
`build/xcode-intel/Build/Products/{Debug,Release}` and published to
`../game/bin/valve_avi.dylib`. This target excludes the original Bink SDK,
32-bit Bink dylib and QuickTime/Carbon dependencies. Other platform targets
retain the original selection.

The helper downloads the pinned official FFmpeg 6.1.6 source archive, verifies
its SHA256, and builds static x86-64 avformat, avcodec, avutil, swscale and
swresample libraries in the ignored `build/ffmpeg-intel` directory. Only
Bink/raw-video decoding, Bink DCT/RDFT audio decoding, Bink/AVI demuxing,
local-file access, pixel conversion and audio resampling are enabled;
assembly, network access, external codec libraries and GPL/nonfree options are
not enabled. Source and license files remain in the build directory. No FFmpeg
binaries, source archive or Steam videos are tracked in git. The resulting
module needs no Homebrew FFmpeg dylibs at runtime.

The independent pixel reference requires an FFmpeg 6 CLI with a companion
ffprobe. The test selects `/opt/homebrew/opt/ffmpeg@6/bin/ffmpeg` when present;
otherwise pass `--reference-ffmpeg /path/to/ffmpeg`. It checks that major version
because later libswscale versions use different chroma interpolation. The
module's decoder is also built into an x86-64 test executable and compared with
this independent CLI: three frames of a small synthetic AVI and the existing
`../game/portal2/media/aperture_logo.bik` and `valve.bik` match exactly on this Mac
(test tolerance is one RGB level). Metadata, presence/absence of audio tracks,
rewind, forward seek, invalid paths/frames, end-of-stream behavior, close and
reopen are checked too.

Audio is decoded through a separate demuxer into interleaved stereo float PCM
at 48 kHz, allowing the AudioQueue buffers to run ahead without consuming the
video demuxer's packets. The first selected audio stream is used and multichannel
input is downmixed to stereo. The complete `valve.bik` track produces 626939
stereo PCM frames and matches the independent FFmpeg reference with maximum
sample difference below 0.0000002 on this Mac. Tests check finite/non-silent
samples, exact duration, resampler draining, rewind, sample-accurate seek and
seeking past the audio tail. A silent movie correctly has no audio decoder.

`--audio-output` additionally plays briefly through the real default macOS
AudioQueue output at low volume, then mutes it. It checks the device media clock,
actual volume parameter, pause/resume, seek while playing and paused, final
partial-buffer completion, and repeated open/start/dispose while callbacks are
active. This needs an available audio device; omit the flag for decoder-only
checks. Debug and Release pass both checks. No system output volume is changed.

The real dylib test checks `RTLD_NOW`, the factory, `QueryInterface`, missing
dependencies, invalid-handle outputs and missing-file rejection.
With `--launcher`, real runtime modules are staged in a temporary game root;
the launcher resolves `VBik001` and reaches the deliberately absent
`vguimatsurface.dylib` / `VGUI_Surface031`.

The adapter implements video materials, RGBA texture regeneration, frame
queries, synchronous updates, swap timing, pause/unpause, looping and frame
seeking. Frame seeks decode from the beginning for accuracy, so long seeks can
be slow. Only loose local movies are resolved (`FILTER_CULLPACK`). The prepared Release game now verifies the positive memory-preloaded menu
material path with visible animated video. The procedural texture requests
8-bit alpha to retain a 32-bit upload format and converts decoder RGBA pixels
to the material system's actual BGRA order. The material disables sRGB sampling
and sRGB output conversion (`$gammacolorread 1`, `$linearwrite 1`), preserving
FFmpeg's display-encoded RGB like the original PC Bik shader. This avoids an
extra gamma conversion that lifted black levels and washed out the menu video.
The independent decoder tests do
not create a fake material system. Full campaign A/V synchronization and all
movie transition paths are not certified by the menu check.

Audio uses the AudioQueue sample clock as the video's playback time base;
video catches up after slow rendering rather than slowing the audio timeline.
`Update` also checks the presentation deadline itself, as the original Bink
adapter does; startup movies call it every render without `ReadyForSwap`.
Normal startup plays `media/startupvids.txt`. Both `-novid` and `-dev` deliberately
skip that list, so omit them when checking the Valve intro.
For development, run `devtools/launch_portal2_dev.command` (also double-clickable
in Finder). It selects the latest prepared runtime from
`build/menu-tests/latest.json`, enables `-dev -novid -console` and keeps the
normal app's intro-enabled launch unchanged. Additional arguments are forwarded
to the game, e.g. `devtools/launch_portal2_dev.command +map sp_a1_intro1`.
Use `devtools/launch_portal2_dev.command --intro` to retain startup movies and
enable developer output and the console afterwards with `+developer 1 +showconsole`.
This mode omits `-dev`, `-novid` and `-console`, which skip the startup list.
Pause freezes both paths, seek synchronously disposes the queue before rebuilding
it at the new sample position, and looping rewinds both paths. Audio tail frames
are allowed to finish before ending/looping the movie. `BIK_NO_AUDIO` creates neither the dedicated audio decoder nor AudioQueue and silent videos use a monotonic wall clock.
`UpdateVolume` applies `volume * movie_volume_scale`, clamped to 0..1. Audio
initialization/output errors fail playback explicitly instead of silently muting
the movie. Queue disposal joins callbacks before releasing decoder resources.

`BIK_PRELOAD` reads the compressed movie into memory before creating its
material. `PrecacheMovie` keeps shared compressed bytes indexed by the original
IBik case-insensitive base-filename convention; lookups accept full paths and
an omitted `.bik` extension. Video and audio use separate seekable FFmpeg AVIO
readers over the same immutable bytes. Neither reader opens the source file
when memory data is supplied. Cache eviction removes its ownership only;
active materials and audio queues retain the data until they close. Audio
seek/reopen retains the memory source. Residency queries report whether the
material actually uses memory input, including a cache hit without BIK_PRELOAD.
Empty, missing and unreadable files fail preloading. The cache keeps compressed
file bytes rather than all decoded video frames, and explicit eviction or
shutdown releases cached ownership. The old recording/QuickTime interfaces are not exposed by
this x86-64 target. Only the default macOS output device is selected; this does
not implement device switching, a surround output mixer or language-track selection.

## Intel VGUI material surface

`vguimatsurface` and its `vgui_surfacelib` dependency now build for macOS
x86-64 in Debug and Release. VPC still generates the Xcode projects:

```sh
./devtools/bin/vpc /osx64 +tier0 +tier1 +interfaces +vstdlib +mathlib +tier2 +tier3 +bitmap +dmxloader +vgui_controls +vgui_surfacelib +vguimatsurface /mksln vguimatsurface_osx64 /nop4add
xcodebuild -project vguimatsurface_osx64.xcodeproj -scheme All \
  -configuration Release -derivedDataPath build/xcode-intel \
  -destination 'generic/platform=macOS' CODE_SIGNING_ALLOWED=NO build
python3 devtools/test_vguimatsurface_macos.py --configuration Release --launcher
```

Replace `Release` with `Debug` to build/test that configuration. The dylib is in
`build/xcode-intel/Build/Products/{Debug,Release}` and published to
`../game/bin/vguimatsurface.dylib`. No generated projects, binaries or game
fonts are tracked. This remains an Intel/Rosetta port, not native ARM64.

The original macOS font backend uses ATSU, which is unavailable in the 64-bit
SDK. The OSX64 target now uses CoreText/CoreGraphics through the existing
`COSXFont` API; OSX32 retains ATSU. It implements actual glyph metrics,
Unicode rasterization, kerning, bold/italic traits and the existing VGUI font
effects. Custom TTF data and Valve `.vfont` files are registered from copied
memory for this process. No fontconfig/FreeType runtime is added. The older
[`Elc3r/source-engine`](https://github.com/Elc3r/source-engine) fork was checked for dependencies and its CEF-free build, but
its FreeType font backend was not copied into this Cocoa target. Pixel metrics
need not match the original ATSU implementation exactly.

The test loads the real dylib with `RTLD_NOW`, checks `VGUI_Surface031`,
`SchemeSurface001` and the `MatSystemSurface006` query, including the adjusted
pointers between multiple-inheritance interfaces. It creates a font through
ISchemeSurface/FontManager and queries multiline Unicode text metrics through
ISurface. Connection correctly fails when filesystem/material-system/VGUI
dependencies are absent. A separate executable links the actual built
`libvgui_surfacelib.a` and checks Latin, accented, Greek and supplementary
glyphs, top-down rows and descenders, AV kerning, traits, outlines/shadows,
Gaussian blur, underline, monochrome coverage and destination-buffer guards.
It also loads the existing
`../game/platform/resource/linux_fonts/LiberationSans-Regular.ttf` and
`../game/platform/vgui/fonts/univercl.vfont`, verifies real registration and
rasterization, duplicate registration and source-buffer ownership.

The removed 64-bit `SetThemeCursor` calls are replaced with a Cocoa NSCursor
bridge. Visibility and position continue through the existing input/launcher
systems. Diagonal resize cursors use the vertical resize shape, and busy/wait
cursors use the arrow because Cocoa provides no public busy cursor selector.
Cursor selection is built, but interactive cursor behavior is not covered by
the CPU-only smoke test.

The repository has no matching 64-bit macOS CEF runtime or wrapper. OSX64
therefore excludes CEF; `CreateHTMLWindow` explicitly warns and returns null.
HTML panels are unavailable in this stage. Other platform selections retain
their previous behavior.

With the previous runtime modules and Steam API library built, `--launcher`
stages the real modules in a temporary game root. The launcher now resolves
`VGUI_Surface031` and reaches the deliberately absent `vgui2.dylib` /
`VGUI_ivgui008`. This verifies discovery before Connect/Init, not a fully
initialized surface. GPU texture upload, drawing UI panels, material lifecycle
and full VGUI initialization still require the unfinished graphics/VGUI modules
and are not claimed by these tests.

## Intel VGUI core

The `vgui_dll` VPC target now builds `vgui2.dylib` for macOS x86-64 in Debug
and Release. It keeps Portal 2's native Cocoa/Carbon input backend, rather than
importing the older [`Elc3r/source-engine`](https://github.com/Elc3r/source-engine) fork's SDL/InputWin32 implementation. The
only source compatibility change needed for this build replaces the removed
64-bit `GetGlobalMouse` fallback with `CGEventGetLocation`, preserving global
top-left screen coordinates before subtracting the surface's window bounds.
OSX32 retains its original Carbon call; OSX64 links CoreGraphics explicitly.

```sh
./devtools/bin/vpc /osx64 +tier0 +tier1 +interfaces +vstdlib +mathlib +tier2 +tier3 +bitmap +dmxloader +vgui_controls +vgui_surfacelib +vgui_dll /mksln vgui2_osx64 /nop4add
xcodebuild -project vgui2_osx64.xcodeproj -scheme All \
  -configuration Release -derivedDataPath build/xcode-intel \
  -destination 'generic/platform=macOS' CODE_SIGNING_ALLOWED=NO build
python3 devtools/test_vgui2_macos.py --configuration Release --launcher
```

Replace `Release` with `Debug` to build/test that configuration. The dylib is in
`build/xcode-intel/Build/Products/{Debug,Release}` and published to
`../game/bin/vgui2.dylib`. Both configurations pass the runtime checks under
Rosetta; no generated projects or binaries are tracked.

The test loads the real dylib with `RTLD_NOW` and checks its six original
interfaces: `VGUI_ivgui008`, `VGUI_Panel009`, `VGUI_Scheme010`, `VGUI_System010`,
`VGUI_Input005` and `VGUI_InputInternal001`. It verifies factory/QueryInterface
agreement, rejection of unknown interfaces, start/stop and sleep state, invalid
panel handles, separate input contexts, key/mouse press/release state, typed
keys, reset and restoration of the default context, VGUI context lifecycle,
and real system/frame clocks. Connection without filesystem and localization
fails explicitly. The test does not modify the user's clipboard or preferences.

With the previous runtime modules and Steam API library available, `--launcher`
stages the real modules in a temporary game root. The launcher now resolves
`VGUI_ivgui008` and reaches the absent `localize.dylib` / `Localize_001` during
dependency discovery. Full positive Connect/Init, panel allocation and message
routing, rendering, focus changes and onscreen cursor behavior remain to be
tested with localization and the graphics backend available. Existing platform
limitations, including the original macOS IME placeholders, are unchanged.
This stage adds no replacement input, surface or localization implementations.

## Intel localization runtime

`localize.dylib` now supplies the original `Localize_001` interface for macOS
x86-64. The repository previously contained the interface and a VPC project
reference but no implementation or `localize/localize.vpc`. The imported base
is the separate local `cstrike15_src/localize` module: its ILocalize virtual
methods match Portal 2, whereas the older [`Elc3r/source-engine`](https://github.com/Elc3r/source-engine) implementation is
embedded in VGUI and exposes an older interface. Original copyright notices
are retained. `devtools/localize_import.json` records SHA256 hashes of the donor
implementation, VPC script and interface; that donor directory has no git
metadata. Portal 2's public interface header is unchanged.

```sh
./devtools/bin/vpc /osx64 +tier0 +tier1 +interfaces +vstdlib +mathlib +tier2 +localize /mksln localize_osx64 /nop4add
xcodebuild -project localize_osx64.xcodeproj -scheme All \
  -configuration Release -derivedDataPath build/xcode-intel \
  -destination 'generic/platform=macOS' CODE_SIGNING_ALLOWED=NO build
python3 devtools/test_localize_macos.py --configuration Release --launcher
```

Replace `Release` with `Debug` for that configuration. Both build and pass the
checks under Rosetta. The dylib is in
`build/xcode-intel/Build/Products/{Debug,Release}` and published to
`../game/bin/localize.dylib`. It needs the existing tier0/vstdlib runtime and
system libiconv; there is no new VGUI, Steam API or third-party dylib dependency.
Generated projects, build outputs and test fixtures remain ignored or temporary.

The module connects through the real filesystem/cvar factory. Language choice
uses `-language` first and the optional application-provided VGUI system's
language preference otherwise, retaining English fallback. The direct VGUI
controls dependency and unused registry/Steam link inputs were removed. The
module exposes QueryInterface and clears its table, callbacks and frequency
cache on shutdown. No translation or localization operation is replaced by a
stub.

File strings are decoded from UTF-16LE into macOS's four-byte wchar_t with
bounded iconv conversion, including surrogate pairs. UTF8 lookup uses a buffer
large enough for the complete token. Asian character-frequency data is converted
to native wchar_t rather than cast from UTF-16 memory, and follows the requested
language. Formatting reserves space for the terminating code unit; the 64-bit
variadic path copies va_list before extracting arguments. Saving writes actual
UTF-16 code-unit counts, with quote/newline escaping. Reloading snapshots the
file list instead of mutating the list being iterated. The fast-value cache
iterates live tree nodes, including after RemoveAll/reuse, rather than assuming
the nodes occupy indices zero through Count-1.

The test uses the real built localization, filesystem and vstdlib modules. It
checks missing-dependency rejection, Connect/Init/Shutdown/restart, case-insensitive
and #-prefixed lookup, indices and filenames, English fallback plus Czech
selection, platform conditionals, empty/duplicate/missing tokens, UTF8 conversion
and counts, a supplementary Unicode scalar, a 3000-character token, indexed
variadic and named substitutions, output-buffer guards, change callbacks,
reload, UTF-16 save/read round trips, malformed file rejection, fallback search
paths with higher-priority overrides, and -all_languages longest-text selection
with a real text-query callback. It also reads the existing
`../game/portal2/resource/portal2_{english,czech}.txt` and
`japanese_frequency.txt`. Game assets and user preferences are not modified;
editor writes are confined to temporary fixtures.

With the previous modules built, `--launcher` confirms that dependency discovery
now completes and startup reaches the real material system's Connect phase.
The next blocker is the absent `shaderapidx9.dylib`. A null-factory check in
`CMaterialSystem::Connect` replaces the previously observed null call with an
explicit warning and connection failure. Rebuild materialsystem in Debug and
Release from `materialsystem_osx64.xcodeproj` when using this test. No substitute
shader API is supplied. Full engine initialization, UI rendering, every language,
and complete DLC/VPK/ZIP localization layering remain unverified; the tested
fallback layering uses loose files. This is still an Intel/Rosetta port.

## Intel shader API (TOGL/OpenGL)

`shaderapidx9.dylib` now builds for macOS x86-64 in Debug and Release using the
existing VPC-selected Cocoa TOGL/OpenGL path (`DX_TO_GL_ABSTRACTION`). It retains
Portal 2's shader API and shader-loading implementation. No empty shader API,
replacement renderer, SDL migration or new graphics stubs were added. The older
[`Elc3r/source-engine`](https://github.com/Elc3r/source-engine) port at `158e32ae` provided the reference for pointer-sized
private shader IDs, invalid sentinels and shader-file-cache indices.

```sh
./devtools/bin/vpc /osx64 +tier0 +tier1 +interfaces +vstdlib +mathlib +tier2 +togl +bitmap +vtf +videocfg +bzip2 +shaderapidx9 /mksln shaderapidx9_osx64 /nop4add
xcodebuild -project shaderapidx9_osx64.xcodeproj -scheme All \
  -configuration Release -derivedDataPath build/xcode-intel \
  -destination 'generic/platform=macOS' CODE_SIGNING_ALLOWED=NO build
python3 devtools/test_shaderapidx9_macos.py --configuration Release --launcher
```

Replace `Release` with `Debug` to build/test that configuration. The dylib is in
`build/xcode-intel/Build/Products/{Debug,Release}` and published to
`../game/bin/shaderapidx9.dylib`. It links the already built `libtogl.dylib`,
tier0/vstdlib and system frameworks. Projects, binaries and test staging roots
remain ignored. This is still Intel/Rosetta, not a native ARM64 renderer.

Private vertex/pixel shader IDs and shader-file-cache indices now retain the
full pointer-sized indices of CUtlFixedLinkedList. The private invalid shader
sentinel is pointer-sized -1, and snapshot ordering compares complete IDs rather
than narrowing an address difference to int. The -force_vendor_id override now
checks the parsed integer instead of comparing its string pointer with zero.

The public ShaderAPITextureHandle_t remains a 32-bit ID with zero invalid. The
private texture list now maps positive IDs to stable CUtlBlockLinkedList slots;
list growth cannot move existing texture records or truncate their addresses.
The allocator's missing INVALID_INDEX constant was added for compatibility with
CUtlLinkedList's existing compile-time checks. The module checks the ID width
at compile time. Debug vertex-allocation tracking uses complete addresses as
map keys, including buffers with identical lower 32 bits, rather than truncating
pointers into its former unsigned-int hash keys.

The test loads the real dylib with RTLD_NOW and checks seven factories:
ShaderDeviceMgr001, ShaderDevice001, ShaderApi029, ShaderShadow010,
MaterialSystemHardwareConfig013, DebugTextureInfo001 and VBAllocTracker001.
It checks manager/hardware QueryInterface agreement, unknown-interface rejection,
initial inactive-device state, invalid texture IDs, and missing-dependency
rejection without assertions. A direct test of the actual texture-slot storage
checks nonzero IDs, stable addresses through growth, iteration and purge. Debug
also checks distinct vertex-allocation identities sharing their lower 32 bits.
TOGL disconnect now only runs if its matching connect was reached, including
when the shader device manager rejects dependencies before creating a device.

With all previous runtime modules built, --launcher stages the real modules in
a temporary game root without game assets. The launcher now loads shaderapidx9,
connects the app systems and reaches search-path setup, where the intentionally
absent GameInfo.txt produces exit 255. The Cocoa TOGL path enumerates native
renderer/display capabilities on this Mac; no graphics provider is substituted.
The Debug test also rejects assertions during cleanup.

This path exposed an existing CMDLCache disconnect imbalance: MDLCache004 and
VStudioDataCache005 share one object and one guarded Connect, but both interfaces
previously ran the base Disconnect. Disconnect now uses the same connection
guard and clears it even when the material-system pointer is absent. Rebuild
`datacache_osx64.xcodeproj` in Debug and Release for the launcher test. The
existing datacache smoke test now exercises both Connect/Disconnect interfaces
without initializing model rendering, and verifies that no assertion occurs.

These checks do not set a rendering mode, upload GPU textures, translate/link
actual game shaders, draw a frame through IShaderAPI, or initialize the complete
engine. The standard shader DLLs and the subsequent probe with real game assets
are covered below. Full shader-cache loading, queued rendering and Portal
2-specific visual effects still need integration testing.

## Standard shader DLLs on macOS x86-64

`stdshader_dx9` and `stdshader_dbg` now build in Debug and Release. The debug
shader VPC project has POSIX paths for the existing generated `.inc` headers and
links mathlib/shaderlib. Explicit float conversions in the standard shader
sources preserve the old expressions while allowing modern Clang's C++11
initializer-list checks. The older [`Elc3r/source-engine`](https://github.com/Elc3r/source-engine) port at `158e32ae` provided
references for conversions in water, spritecard, HDR sky, floatcombine and morph
constants. No generated shader headers or game bytecode were replaced.

```sh
./devtools/bin/vpc /osx64 +tier0 +tier1 +interfaces +vstdlib +mathlib +shaderlib +stdshader_dx9 +stdshader_dbg /mksln stdshaders_osx64 /nop4add
xcodebuild -project stdshaders_osx64.xcodeproj -scheme All \
  -configuration Release -derivedDataPath build/xcode-intel \
  -destination 'generic/platform=macOS' CODE_SIGNING_ALLOWED=NO build
python3 devtools/test_stdshaders_macos.py --configuration Release
```

Replace `Release` with `Debug` for the other configuration. Products are in
`build/xcode-intel/Build/Products/{Debug,Release}` and published to `../game/bin`.
The projects, binaries, audit reports and runtime staging directories are ignored.
These libraries still target Intel/Rosetta rather than native ARM64.

The test loads both real DLLs with RTLD_NOW, queries ShaderDLL004, rejects an
unknown interface and out-of-range registry indices, walks shader parameter
metadata, and checks representative Portal 2 material shaders. There are 120
material shaders and 287 combo registrations in stdshader_dx9, and six material
shaders and 26 registrations in stdshader_dbg. It tests missing-dependency
rejection and successful Connect/Disconnect using real vstdlib, materialsystem
and shaderapidx9 factories, with the cvar service connected and initialized.
Debug also rejects assertions during this lifecycle.

The test audits the registered combo ranges against loose assets in
`../game/platform/shaders/fxc` (override with `--shaders`). All 277 distinct shader
names have matching total/dynamic combo counts in the local Steam Portal 2 VCS
assets in both configurations. Detailed results are written to
`build/stdshaders-tests/{Debug,Release}/vcs-audit.json`. The audit reports missing
assets, unsupported versions and mismatches separately; counts alone cannot
prove combo ordering, bytecode semantics or successful GPU translation. No HLSL
compiler is run: the original checked-in `.inc` files and game `.vcs` are used.

With all prior runtime modules available, `--launcher` stages an isolated writable
MOD and platform directory, copies cfg/loose metadata including glbaseshaders.cfg,
and mounts the original base/DLC game assets as later GAME search paths. It uses
`../game` by default, overridable with `--game-root`, and keeps diagnostics in
`build/stdshaders-tests/{Debug,Release}/launcher.log`. It does not write into the
original game directory. The current fatal boundary is the missing
`matchmaking.dylib` in CModAppSystemGroup::Create. Use `--launcher-runs 3` with
`--launcher` to repeat the startup probe in fresh processes. Logs are retained as
`launcher-1.log`, etc., with exit codes in `launcher-result.json`. An earlier
crash, assertion or missing base shader cache makes the test fail. Three fresh
process starts passed in each configuration with the original MTGL mode, reaching
missing matchmaking without earlier assertions or renderer crashes.

The first integration probes exposed heap corruption in TOGL's debug font:
GenDebugFontTex filled a 128x128 A8R8G8B8 texture using `unsigned long *`. On
macOS64 that writes 128 KiB into its 64 KiB backing allocation. The later crashes
appeared in unrelated consumers, including the driver's glPixelStorei command
packer and filesystem locale/uppercase handling. Texels now use uint32, matching
the older [`Elc3r/source-engine`](https://github.com/Elc3r/source-engine) port at `158e32ae`. SetDisplayParams also returns
its success value explicitly, as in that port.

Use `--launcher --guard-malloc` to inject Apple's libgmalloc into only the staged
launcher and catch writes beyond heap allocations. GuardMalloc diagnostics are
kept under `build/stdshaders-tests/{Debug,Release}/guard-malloc`. The pre-fix
library failed during device creation at the debug-font generation call with
GuardMalloc. After the fix, one GuardMalloc startup passed in each configuration
up to the missing matchmaking module, without earlier assertions or heap faults.
The original OpenGL MTGL selection is preserved; changing driver modes did not
reliably resolve the heap overwrite.

Capability queries for D24X8, D16, D24X4S4 and D15S1 depth surfaces now return
D3DERR_NOTAVAILABLE without asserting: TOGL's surface implementation supports
D24S8. The default backbuffer reference check now accounts for the device's
ownership retained after GetRenderTarget; HDR target and Windows D3D checks
remain. The older [`Elc3r/source-engine`](https://github.com/Elc3r/source-engine) port at `158e32ae` provided the reference
for TOGL retaining the backbuffer. The unconditional POSIX minidump placeholder
assert was removed from the normal startup path; no SEH/minidump substitute was
introduced.

The launcher also reports an unavailable running Steam client; Steam integration
remains unverified. The provisional physics module still reports its Portal 2
limitations.

These checks do not prove a rendered frame, full GPU shader-cache loading, queued
rendering, complete engine startup or functional Portal 2 effects. Matchmaking,
client/server and the remaining startup dependencies are separate stages.

## Portal 2 matchmaking on macOS x86-64

The Portal 2 VPC targets `gcsdk`, `matchmakingbase` and `matchmaking` build for
Intel/Rosetta. The DLL is published to `../game/portal2/bin/matchmaking.dylib`;
configuration-specific products are retained under
`build/xcode-intel/Build/Products/{Debug,Release}`.

First prepare Protobuf 2.3.0 from the vendored sources:

```sh
python3 devtools/setup_protobuf_macos.py --configuration Release
python3 devtools/setup_protobuf_macos.py --configuration Debug
./devtools/bin/vpc /osx64 /portal2 +tier0 +tier1 +interfaces +vstdlib +mathlib +tier2 +tier3 +gcsdk +matchmakingbase +matchmaking /mksln matchmaking_osx64 /nop4add
xcodebuild -project matchmaking_osx64.xcodeproj -scheme All \
  -configuration Release -derivedDataPath build/xcode-intel \
  -destination 'generic/platform=macOS' CODE_SIGNING_ALLOWED=NO build
python3 devtools/test_matchmaking_macos.py --configuration Release --launcher
```

Replace `Release` with `Debug` to build/test the other configuration. The setup
helper normalizes archived CRLF scripts in an ignored build copy and uses the
original configure/make build for this third-party dependency. It builds native
`protoc` for the host and separate x86-64 Debug/Release runtime archives. No
system Protobuf version or external download is used. Protobuf's message.cc now
explicitly includes istream/ostream for modern libc++; its wire version and
schemas remain unchanged. VPC's OSX64 proto rule uses `devtools/bin/protoc_macos`
instead of the bundled i386 executable. The OSX32 rule remains unchanged.
Both generated .pb.cc implementations are included in gcsdk; generated sources,
compiler/runtime binaries and the VPC Portal 2 marker remain ignored. The DLL
links the matching configuration's Protobuf archive, rather than a shared
last-published Debug/Release copy.

GCSDK profiling keys retain complete job-name pointers in uintp maps; lock
addresses are printed with %p. Its TLS send buffer uses an unambiguous null test.
Portal 2 title-data offsets are explicitly converted to the existing public
32-bit fields with compile-time size bounds. Retail DLC sentinel IDs preserve
their original 32-bit patterns. Public matchmaking interfaces and profile
structures were not widened.

The smoke test loads the real DLL with RTLD_NOW, queries MATCHFRAMEWORK_001,
checks QueryInterface identity and unknown-interface rejection, verifies the
real two-player Portal 2 title, 130 unique profile fields against block sizes,
DLC sentinels, extension pointer/refcount handling and queued nested events.
It also links the actual gcsdk archive and tests small/TLS and large/pooled
protobuf envelopes, embedded NUL payloads, complete 64-bit job/owner/version
values and packet reference cleanup. Serialized header bytes are compared with
an independent Python little-endian wire reference and decoded by the native
Protobuf 2.3.0 compiler.

`--launcher` reuses the isolated real-data staging test with matchmaking included
and now reaches `Sys_Error: Could not load library client`. Asset-only search-path
mirrors exclude the published game bin directories, and the requested module is
staged in the sandbox's portal2/bin. This prevents a Release test from loading a
Debug DLL published by a concurrent/recent build. Reports are kept in
`build/stdshaders-tests/{Debug,Release}/with-matchmaking`. The earlier shader-stage
test still omits matchmaking by default and retains its original missing-module
boundary. This probe demonstrates loading the matchmaking factory, not full
matchmaking initialization: the engine loads client/server modules before
connecting this new app-system group. No fake Steam interfaces were supplied.
A running Steam client, player-profile lifecycle, online sessions, lobby/voice
behavior and Game Coordinator operations are not verified. The original VPC
`NO_STEAM_GAMECOORDINATOR` setting is preserved.

Both Debug and Release builds and smoke tests passed. Each isolated launcher
probe reached the missing client boundary without assertions. The shader-only
Release launcher test was also rechecked after the asset-path isolation change
and still reaches its intentional missing-matchmaking boundary. Re-running the
Protobuf preparation helper reuses the already built compiler/runtime archives.

## Intel bonesetup and choreography libraries

The existing VPC projects produce `libbonesetup.a` and `libchoreoobjects.a` for
macOS x86-64. Bone alignment checks now use `uintp` rather than narrowing array
addresses to 32 bits. Model file offsets and the choreography binary format are
unchanged. No choreography implementation changes were needed.

```sh
./devtools/bin/vpc /osx64 +tier0 +tier1 +interfaces +vstdlib +mathlib +bonesetup +choreoobjects /mksln animation_osx64 /nop4add
xcodebuild -project animation_osx64.xcodeproj -scheme All \
  -configuration Release -derivedDataPath build/xcode-intel \
  -destination 'generic/platform=macOS' CODE_SIGNING_ALLOWED=NO build
xcodebuild -project animation_osx64.xcodeproj -scheme All \
  -configuration Debug -derivedDataPath build/xcode-intel \
  -destination 'generic/platform=macOS' CODE_SIGNING_ALLOWED=NO build
python3 devtools/test_animation_macos.py --configuration Release
python3 devtools/test_animation_macos.py --configuration Debug
```

Both configurations built and passed the CPU smoke test without assertions.
The test also uses the previously built tier2/tier3 libraries and compiles the
real `public/studio.cpp` consumer support. Its in-memory model checks bind poses
and bone masks, parent/root transforms, packed Quaternion48/Vector48 animation,
aligned position/rotation blending, bone-cache pointers above 4 GiB, cache expiry
and updates, a reachable two-bone IK chain, and linear/angular velocities.

The choreography checks construct an actor/channel/event scene, round-trip its
compiled binary representation with a caller-provided string pool, verify the
CRC and relative tag, check deep-copy ownership, and run start/process/end
callbacks to completion. An incorrect binary tag is rejected. This does not
exercise VCD text parsing, external MDL animation blocks, virtual models, or
game-driven animation and scene playback. There are no replacement engine
providers in the test. The Portal 2 client/server are still missing; this stage
does not change the launcher's existing missing-client boundary.

## Intel particle library and CPU simulation

`particles` builds as `libparticles.a` for macOS x86-64 in Debug and Release,
including the original `USE_BLOBULATOR` code paths. Particle address logging uses
`%p`; the pointer-derived random seed is explicitly narrowed to its existing
32-bit representation. Blobulator's integer `round`/`trunc` helpers and their
call sites are renamed to `BlobulatorRound`/`BlobulatorTrunc` to avoid conflicts
with modern libc++. Their original calculations, including POSIX behavior for
negative inputs, are preserved.

The PCF smoke test exposed a DMX crash in `CUtlSymbolTableLargeMT`: the tree
adapter and its callers narrowed pointer-backed hash handles to `int`. These
now retain `intp` throughout insertion, lookup and invalid-index comparisons.
No symbol object layout or PCF format changes. The tier1 regression test also
covers MT symbol insertion across pools, lookup above 4 GiB, commit/enumeration,
the missing-symbol sentinel and case-insensitive lookup.

```sh
./devtools/bin/vpc /osx64 +tier0 +tier1 +interfaces +vstdlib +mathlib +tier2 +tier3 +dmxloader +bitmap +vtf +particles /mksln particles_osx64 /nop4add
xcodebuild -project particles_osx64.xcodeproj -scheme All \
  -configuration Release -derivedDataPath build/xcode-intel \
  -destination 'generic/platform=macOS' CODE_SIGNING_ALLOWED=NO build
xcodebuild -project particles_osx64.xcodeproj -scheme All \
  -configuration Debug -derivedDataPath build/xcode-intel \
  -destination 'generic/platform=macOS' CODE_SIGNING_ALLOWED=NO build
python3 devtools/test_particles_macos.py --configuration Release
python3 devtools/test_particles_macos.py --configuration Debug
python3 devtools/test_tier1_macos.py --configuration Release
python3 devtools/test_tier1_macos.py --configuration Debug
```

The CPU test loads generated binary and text PCF fixtures through the real DMX
loader. It registers the archive's built-in operators, initializers, emitters
and constraints, using the existing default particle query and no material
system. It checks seven-particle SIMD tails, a burst capped at 32 particles,
fixed-seed reproducibility, control-point-relative box initialization, lifetime,
gravity-driven movement, nonrepeating emission, decay and completion, and
serialization of a registered definition. Test binaries/runtime copies are in
`build/particles-tests/{Debug,Release}`.

The complete archive and its base dependencies built in both configurations;
both particle CPU tests and both tier1 regression tests passed without simulation
assertions. Force-generator and renderer registration are deliberately outside
this CPU test: Blobulator remains a separate library stage before the full
client can link. Its other call sites received only the matching helper rename;
the complete Blobulator library has not been built or validated here. This stage
does not verify gel simulation, particle rendering, world collision, real game
PCF assets or client integration, and does not change the missing-client startup
boundary.

## Intel Blobulator build and particle linkage

The existing Blobulator VPC project now builds its complete `libblobulator.a`
archive in Debug and Release for macOS x86-64. The existing post-build step
publishes it as `lib/common/osx64/blobulator.a`. Build products and generated
projects remain ignored.

Compatibility fixes preserve full pointer width in alignment/address checks,
calculate the light-bucket section transfer size from a byte-pointer difference,
and explicitly narrow bounded grid coordinates to `cube_index_t`. The two
software-cache test harness classes retain 16-byte alignment and reduce unused
padding to preserve their 32-byte size when their pointer members grow.

A CPU regression also exposed an existing overflow in the legacy physics cache:
the default radius/cube ratio generates more neighbor-search cells than its
fixed 125-entry checklist. The checklist now uses the existing `SmartArray`
container and grows as needed, retaining every generated offset/mask and
clearing its logical size when parameters change. No neighbor-search algorithm
or force approximation was substituted.

With the earlier particle/base-library products available:

```sh
./devtools/bin/vpc /osx64 +blobulator /mksln blobulator_osx64 /nop4add
xcodebuild -project blobulator_osx64.xcodeproj -scheme All \
  -configuration Release -derivedDataPath build/xcode-intel \
  -destination 'generic/platform=macOS' CODE_SIGNING_ALLOWED=NO build
xcodebuild -project blobulator_osx64.xcodeproj -scheme All \
  -configuration Debug -derivedDataPath build/xcode-intel \
  -destination 'generic/platform=macOS' CODE_SIGNING_ALLOWED=NO build
python3 devtools/test_blobulator_macos.py --configuration Release
python3 devtools/test_blobulator_macos.py --configuration Debug
```

Both builds and both smoke tests passed without assertions. The tests exercise
nearby-particle candidates and distant-cell exclusion, cache clearing, repeated
multi-tile iteration, aligned free-list exhaustion/release, atomic-stack
push/pop/reset at addresses above 4 GiB, bounded section transfer size, and
the real light-bucket renderer factory's parameter calculations, pooling,
allocation and cleanup. The renderer lifecycle check does not submit geometry
or use a graphics context. Reports/binaries are in `build/blobulator-tests`.

The runner also invokes `test_particles_macos.py --with-blobulator`. This mode
links the real archives and registers all built-in simulation and rendering
operator groups, then repeats the binary/text PCF emission, motion and decay
checks. Its artifacts are separate under
`build/particles-tests/{Debug,Release}/with-blobulator`; the original CPU-only
test remains available without the flag.

The original `#undef USE_BLOBULATOR` before the experimental Lennard-Jones force
in `builtin_particle_forces.cpp` is preserved. That force was already disabled
in the source; building Blobulator does not enable it. Full gel physics,
surface polygonization/drawing, portal clipping and client integration have
not been verified here. The launcher still lacks the client module. No
replacement material system, mesh or other engine provider was added.

## Intel raytrace and meshutils libraries

The existing VPC projects produce `libraytrace.a` and `libmeshutils.a` for macOS
x86-64 in Debug and Release. The raytracer's SIMD sign mask is stored as
`uint32`, preserving its bit pattern while avoiding a modern Clang narrowing
error. This matches [`Elc3r/source-engine`](https://github.com/Elc3r/source-engine)'s `trace2.cpp`.

Geometry regression tests exposed two existing convex-hull bugs, also present
in the unmodified `cstrike15_src` reference. Initial tetrahedron construction
could select an edge endpoint again, or choose its fourth point on the seed
triangle's plane. It now selects the third point by distance from the edge and
the fourth from both sides of the plane, preserving outward face orientation.
During hull expansion, removed neighboring faces could also lose their own
farthest points unconditionally. Those points now pass through the same new-face
plane test as the other candidates. No replacement hull library was introduced.

With the previously built mathlib/tier libraries available:

```sh
./devtools/bin/vpc /osx64 +raytrace +meshutils /mksln geometry_osx64 /nop4add
xcodebuild -project geometry_osx64.xcodeproj -scheme All \
  -configuration Release -derivedDataPath build/xcode-intel \
  -destination 'generic/platform=macOS' CODE_SIGNING_ALLOWED=NO build
xcodebuild -project geometry_osx64.xcodeproj -scheme All \
  -configuration Debug -derivedDataPath build/xcode-intel \
  -destination 'generic/platform=macOS' CODE_SIGNING_ALLOWED=NO build
python3 devtools/test_geometry_macos.py --configuration Release
python3 devtools/test_geometry_macos.py --configuration Debug
```

Both builds and both CPU smoke tests passed without assertions. The ray checks
cover four mixed-direction SIMD lanes, nearest-hit IDs/distances/normals, misses,
segment-length limits, front/back culling, skipped triangle IDs, streamed full
batches and partial tails with result pointers above 4 GiB, and scene
serialization with/without colors. Restored scenes repeat the same geometric
checks and consume the expected serialized byte count. The existing packed
KD-node width and serialization format are unchanged.

The mesh checks cover bounds, shared-edge/boundary adjacency, independent copies,
appended index offsets, deindexing, half-space clipping with interpolated UVs,
and quadric simplification. Hull regression fixtures verify the area of a cube
containing an interior point and the volume of a tetrahedron whose X/Z support
directions select the same endpoints. Test products are kept separately in
`build/geometry-tests/{Debug,Release}`.

These are synthetic CPU geometry tests. BSP loading, lighting/render output,
transparent-triangle callbacks, UV atlas generation, degenerate/coplanar hulls
and real game integration have not been verified. There are no fake engine
providers. The launcher still stops at the absent client module;
`puzzlemaker_lib` remains another required client dependency.

## OSX64 client without the unavailable PuzzleMaker

This source tree has `public/puzzlemaker/puzzlemaker.h` and the client's editor
wrappers, but no `puzzlemaker/` implementation or VPC projects. Attempting to
generate `+puzzlemaker_lib` fails with `Cannot open puzzlemaker_lib.vpc`. The
supplied 63 MB `lib/common/puzzlemaker_lib.lib` contains Windows COFF-i386
objects, not a Mach-O x86-64 library. [`Elc3r/source-engine`](https://github.com/Elc3r/source-engine), `hl2_src` and
`cstrike15_src` references do not provide the missing implementation either.

The OSX64 Portal 2 client therefore uses its existing conditional compilation
without `PORTAL2_PUZZLEMAKER`, and omits the corresponding static library. No
null editor implementation or replacement archive was added. PuzzleMaker's
existing Windows/Linux/OSX32 conditions are retained. The game's chamber editor
will be unavailable in the OSX64 target until its implementation can be built.
This is a build configuration change, not a PuzzleMaker port.

Configuration validation used:

```sh
./devtools/bin/vpc /osx64 /portal2 +client +gcsdk /mksln client_osx64 /nop4add /nocheckfiles /force
./devtools/bin/vpc /osx32 /portal2 +client +gcsdk /mksln client_editor_osx32 /nop4add /nocheckfiles
xcodebuild -project client_osx64.xcodeproj -target 'client (portal 2)' \
  -configuration Debug -showBuildSettings -json
xcodebuild -project client_osx64.xcodeproj -target 'client (portal 2)' \
  -configuration Release -showBuildSettings -json
```

These are diagnostic projects: `/nocheckfiles` was used only to inspect the
configuration despite another missing dependency. Both generated property lists
passed `plutil -lint`. The OSX64 Debug/Release definitions and framework link
phases omit PuzzleMaker, while OSX32 retains both. Effective Xcode settings also
confirm `x86_64`, `PLATFORM_64BITS` and `PORTAL2` with no editor define in both
OSX64 configurations. The local report is `build/client-config-audit.json`.
Generated client game/platform markers are now ignored alongside other VPC
outputs.

That diagnostic generation bypassed the absent
`lib/osx64/release/libpng.a`, referenced by `client_econ_base.vpc`. The following
libpng stage resolves this dependency and verifies normal generation. The client
itself was not compiled or loaded by this configuration audit.

## Intel libpng and normal client-project generation

The `png` VPC project builds libpng 1.5.2 as `libpng.a` in both configurations
and publishes `lib/public/osx64/png.a`. Its 15 C sources, four private headers,
README and license come from the local `cstrike15_src/thirdparty/libpng-1.5.2`
reference. The existing public headers/configuration in `public/libpng` match
that reference after newline normalization and are used directly by the build.

Two private headers adapt the original code to the current macOS SDK: use SDK
zlib instead of an absent relative `zlib-1.2.5` header, and use `math.h` instead
of the classic Mac `fp.h` path. The VPC projects explicitly select GNU C99
because the legacy Xcode generator normally labels `.c` sources as C++.
The PNG algorithms and public headers are unchanged. The OSX64 economy/client
library list now links the `png` project product; other platforms retain their
original prebuilt-library path. The client's existing system-zlib link remains.

```sh
./devtools/bin/vpc /osx64 +png /mksln png_osx64 /nop4add
xcodebuild -project png_osx64.xcodeproj -scheme All \
  -configuration Release -derivedDataPath build/xcode-intel \
  -destination 'generic/platform=macOS' CODE_SIGNING_ALLOWED=NO build
xcodebuild -project png_osx64.xcodeproj -scheme All \
  -configuration Debug -derivedDataPath build/xcode-intel \
  -destination 'generic/platform=macOS' CODE_SIGNING_ALLOWED=NO build
python3 devtools/test_png_macos.py --configuration Release
python3 devtools/test_png_macos.py --configuration Debug
./devtools/bin/vpc /osx64 /portal2 +client +gcsdk +png /mksln client_osx64 /nop4add /force
```

Both Intel archives built and passed tests using the repository's public PNG
headers. Independent Python fixtures cover RGB/RGBA, palette transparency,
16-bit grayscale conversion, Adam7 interlacing and truncated input. C memory
callbacks exercise addresses above 4 GiB and recover through libpng's error
callback. Python also independently checks the writer's PNG signature, IHDR,
chunk CRCs, zlib stream and exact RGBA pixels. Artifacts are isolated in
`build/png-tests/{Debug,Release}`.

Link auditing exposed an existing Xcode-generator bug: a target dependency's
`target` field referenced its consumer instead of the required producer, while
the corresponding proxy already referenced the producer. This field now uses
the producer consistently. The generated client has PNG/GCSDK dependencies with
no self-dependencies and links `BUILT_PRODUCTS_DIR/libpng.a`, so its selected
configuration supplies the archive. A fresh standalone consumer build verified
the real dependency ordering:

```sh
./devtools/bin/vpc /osx64 +png +png_link_smoke /mksln png_link_osx64 /nop4add /force
xcodebuild -project png_link_osx64.xcodeproj -scheme png_link_smoke \
  -configuration Release -derivedDataPath build/png-dependency-clean \
  -destination 'generic/platform=macOS' CODE_SIGNING_ALLOWED=NO build
build/png-dependency-clean/Build/Products/Release/png_link_smoke \
  build/png-tests/Release build/png-tests/Release/encoded-xcode.png
```

That directory initially had no products; building only the consumer built PNG
first, linked successfully and passed the same C PNG tests. The standalone C
consumer uses the SDK allocator/zlib and has no engine-library dependency.
Normal client generation now passes source-file validation without
`/nocheckfiles`; the property list also passes `plutil -lint`. The complete
client has not yet been compiled or loaded, and the launcher still lacks it.

## First Intel client compilation: input, UI and metadata

Normal `client_osx64` generation now reaches the client C++ sources. The first
compilation pass fixes these source compatibility problems:

- Explicit relative includes select the game's `iinput.h` in the Portal player
  header and controller-options UI. Xcode's header maps otherwise select the
  unrelated VGUI header with the same basename.
- `CVerifiedUserCmd` uses the common `tier1/checksum_crc.h` definition instead of
  declaring CRC as `unsigned long`, which is 64 bits on macOS LP64.
- QuickPlay declarations/implementation and in-game menu references to the
  PuzzleMaker singleton respect `PORTAL2_PUZZLEMAKER`. Without the editor, closing
  the menu restores FPS controller actions. Existing editor builds retain their
  original paths.
- The asynchronous save/load context is tested directly as a boolean. Player-logo
  proxy arguments contain an encoded player index, converted through `intp`
  before the existing integer-index validation.
- Fog-color and network-graph initializers use explicit numeric conversions.
  Vector/physics save-descriptor macros explicitly convert member offsets to the
  existing `int` metadata field, consistently with `public/datamap.h`; object
  addresses are not stored in these fields.

Generated client Protobuf sources are ignored alongside the GCSDK output.
The client build commands are:

```sh
xcodebuild -project client_osx64.xcodeproj -scheme 'client (portal 2)' \
  -configuration Release -derivedDataPath build/xcode-intel \
  -destination 'generic/platform=macOS' CODE_SIGNING_ALLOWED=NO build
xcodebuild -project client_osx64.xcodeproj -scheme 'client (portal 2)' \
  -configuration Debug -derivedDataPath build/xcode-intel \
  -destination 'generic/platform=macOS' CODE_SIGNING_ALLOWED=NO build
```

A separate compiler check reused each generated configuration's actual Clang
command and response file, with isolated object/log outputs. Eleven translation
units passed in each configuration (22 full compilations, x86-64 objects): the
seven changed `.cpp` files plus `weapon_portalgun_shared.cpp`, `in_main.cpp`,
`ragdoll.cpp` and `soundenvelope.cpp`, covering the changed headers. Commands,
exit codes and artifact paths are recorded in
`build/client-source-checks/report.json`. These are compilation checks, not
runtime tests or a complete client build.

Both full builds stop at the same remaining diagnostic, recorded in
`build/client-source-checks/build-results.json`. The complete client is not yet
linked or loaded. The next known blocker is
`game/shared/precache_register.cpp`: the old `PARTICLE_MATERIAL` path converts
an actual `PMaterialHandle` pointer to `int` and writes it through the generic
precache index output. It needs a full-width handle store, not a cast that merely
silences the compiler. This path remains unchanged in this stage.

## Intel client pointer results and compilation compatibility

The legacy precache callback still takes `int *`: ordinary resource indices are
32-bit integers, while `PRECACHE_INDEX(PARTICLE_MATERIAL, ...)` passes the address
of a `PMaterialHandle` (`CParticleSubTexture *`) through that parameter. The
callback signature, vtable and registration layout are unchanged. Shared inline
helpers now write/reset particle outputs through their actual pointer type;
other outputs still use exactly `sizeof(int)`. The game handler uses these helpers
both before caching and when uncaching, avoiding truncated handles and stale high
pointer bits after clearing. Material lookup still runs when no output is requested.
The server path retains a null particle-material result.

The obsolete `_WIN64` rejection for this particular pointer-storage problem is
removed. This does not constitute a Windows build verification. The conditional
index macro's parameter is also corrected from `_func` to `_condition`, matching
the expression used in its body; the regression test exercises this previously
unexpanded path.

The Portal player's SIMD brush-contact buffer also aligns its stack address via
`uintp` instead of `int`, preserving the upper address bits and the existing
16-byte alignment calculation. Entity-data hash generation converts the pointer
to `uintp` before the existing right shift and explicit 32-bit hash reduction;
full entity pointers remain the lookup keys. Detail sprites copy the entire
four-pointer array using its actual size (32 bytes on this target) and select
coordinates, alpha, color and dictionary pointers through typed lane indices in
both rendering paths. This replaces a fixed 16-byte pointer copy and a shared
four-byte struct shift, which cannot address eight-byte pointer elements.
Shadow diagnostics print `%p`, while packed
shadow/effect indices pass through pointer-sized integers before their intended
16-/32-bit reduction. Effect playback keeps the 32-bit invalid-handle value.

Other small compile fixes use the existing public `libpng/png.h` (retaining the
matching 1.5.2 private struct header), select FPS controller actions when the
PuzzleMaker code is disabled, explicitly convert HUD pixel offsets, retain the
numeric values of byte color-table constants, and test the local-team pointer
against null. The Battery ammo definition uses explicit integer zeros, matching
[`Elc3r/source-engine`](https://github.com/Elc3r/source-engine) and avoiding an ambiguous overload; both original
no-CVar/default-zero and integer-zero paths yield the same values here.

```sh
python3 devtools/test_precache_index_macos.py --configuration Release
python3 devtools/test_precache_index_macos.py --configuration Debug
```

Both tests pass as Intel executables linked to the real tier2/tier1/interfaces
archives and tier0/vstdlib runtime. They exercise the real registration macros
and output helpers with a lookup fixture: addresses above 4 GiB, a payload read
through the stored handle, full pointer clearing on uncache/null lookup, adjacent
32-bit integer guards and pointer sentinels, null output and conditional entries.
The same test also creates, finds, destroys and recreates 256 entity-data
objects through the real `CEntityDataInstantiator` template with colliding
high-address keys, checking zero initialization and duplicate-create behavior.
It does not load the old particle manager, renderer or game. Separate full
compilations of `precache_register.cpp`, `c_impact_effects.cpp` (actual material
registrations) and `portal_player_shared.cpp` pass using both generated client
configurations. Their six commands/results and isolated objects are recorded in
`build/precache-index-tests/compiler-checks/report.json`; runtime tests are in
`build/precache-index-tests/{Debug,Release}`. Detail-object source compilation is
also checked in both configurations, with commands and objects under
`build/precache-index-tests/detail-compiler-checks`; the draw paths have not yet
been exercised with a running renderer.

Both full client configurations now stop at `c_projectedwallentity.cpp`: its
compile-time check correctly rejects using `FIELD_INTEGER` for a `CPhysCollide *`. The same
field is registered as an integer in prediction metadata and read from packed
prediction history with `sizeof(int)`. Supporting the full pointer requires
consistent prediction metadata/copy/history handling; the check and this path
remain unchanged. The client has not yet linked or loaded.
`build/precache-index-tests/build-results.json` records both failure diagnostics,
current objects for all ten changed translation units, the shared-header
consumers and runtime-test results. It distinguishes Xcode-built objects from
isolated compilations with the real generated settings (the impact-effect
consumer and the latest Debug detail-object change).

## Intel projected-wall pointer prediction

The projected wall's active `CPhysCollide *` now uses an opaque
`FIELD_CHARACTER` array with exactly `sizeof(CPhysCollide *)` elements in its
local prediction table. The constructor initializes it to null; history lookup
validates the flattened byte-field count/size and copies `sizeof(pointer)` back
into a pointer variable. The compile-time size check now checks the byte-array
representation. No pointer is sent over the network, and existing field-type
IDs and the public datamap layout are unchanged.

The existing byte-array prediction path already copies and compares every byte.
Its packed storage may be unaligned, so history lookup uses `memcpy`. Two bugs
exposed by this layout are also fixed in the real `CPredictionCopy` backend:

- Copy runs must be contiguous in both normal and packed layouts. A packed-only
  alignment gap now ends the run, preventing the following field from being
  written at the wrong packed offset.
- Field description/comparison now uses destination offsets for the destination
  and source offsets for the source, rather than swapping these when one side
  is packed.

```sh
python3 devtools/test_predictioncopy_macos.py --configuration Release
python3 devtools/test_predictioncopy_macos.py --configuration Debug
```

The standalone fixture compiles the actual `game/shared/predictioncopy.cpp`
using the selected configuration's most recently generated client C++ response
file and links the real mathlib/tier2/tier1/interfaces and tier0/vstdlib products.
A test-only prefix leaves its ConVars/backend intact but does not register the
entity-inspection console command; the unused command body is dead-stripped.
The fixture provides a real clock and null model/entity services, which the
covered byte/int/float paths do not call. It does not instantiate a game wall,
create physics collisions or run the engine.

Both Intel fixtures pass without assertions: a real address above 4 GiB survives
packing/history lookup/restoration, a change only in the upper 32 bits is
reported, null round trips clear all bytes, and packed alignment gaps/object
padding/buffer guards remain untouched. Tests cover all four copy layouts,
local/network/all copy groups and all three comparison/description operations.
Commands and successful runtime results are stored in
`build/predictioncopy-tests/{Debug,Release}/report.json`.

Subsequent client compilation also fixes bounded member-offset conversions in
the paint-power, sound-patch and instructor-symbol descriptor macros, consistently
with the existing `int` metadata offset. Base-animation model locking/unlocking
now decodes the packed 16-bit virtual-model handle through `uintp` before masking.

The full client checks used:

```sh
xcodebuild -project client_osx64.xcodeproj -scheme 'client (portal 2)' \
  -configuration Release -derivedDataPath build/xcode-intel \
  -destination 'generic/platform=macOS' CODE_SIGNING_ALLOWED=NO build
xcodebuild -quiet -jobs 8 -project client_osx64.xcodeproj -scheme 'client (portal 2)' \
  -configuration Debug -derivedDataPath build/xcode-intel \
  -destination 'generic/platform=macOS' CODE_SIGNING_ALLOWED=NO \
  GCC_WARN_INHIBIT_ALL_WARNINGS=YES build
```

The final Debug compile-error check suppresses warnings for that invocation to
avoid minutes of Xcode printing repeated template/assert warnings. The CPU test
fixtures use the normal generated settings. Required pointer-narrowing and
C++11 initializer-narrowing errors were separately confirmed to remain errors
with warning inhibition.

Both full configurations now pass the changed source files and stop at the same
eight errors in `basemodpanel.cpp`: session-pointer narrowing, `CRTime` visibility
and references to the community co-op manager while PuzzleMaker is disabled.
These UI paths remain unchanged in this stage. Current object timestamps,
shared-header consumers, both error lists and links to the successful runtime
reports are recorded in `build/predictioncopy-tests/client-build-results.json`.
The client has not yet linked or loaded; actual wall/physics gameplay remains
unverified.

## Intel client build and module loading

The remaining eight `basemodpanel.cpp` compile errors are fixed. The local
`MigrateHostToClient` KeyValues message now stores and compares a full-width
pointer with `SetPtr`/`GetPtr`; the XUID remains a 64-bit integer. The existing
GCSDK `CRTime` header is available to workshop code outside PuzzleMaker, and the
two community co-op manager references now follow the same PuzzleMaker guard
as the manager's declaration and implementation. This does not enable the
editor or supply a replacement co-op manager.

The generated standalone client project links 20 external static archives from
shared `lib/{public,common}/osx64` paths. Those paths can otherwise contain a
mixture of Debug and Release products. The build helper reads the generated
project's actual archive references, publishes the selected configuration's
existing products, and checks their SHA-256 hashes after the build. PNG and
GCSDK remain native dependencies in the generated project. Build only one
configuration at a time; the publication paths are still shared. This helper
requires the dependency products to have been built already.

After changing `particles.cpp`, rebuild its archive and dependencies first:

```sh
xcodebuild -quiet -jobs 8 -project particles_osx64.xcodeproj -scheme All \
  -configuration Release -derivedDataPath build/xcode-intel \
  -destination 'generic/platform=macOS' CODE_SIGNING_ALLOWED=NO \
  GCC_WARN_INHIBIT_ALL_WARNINGS=YES build
python3 devtools/build_client_macos.py --configuration Release --errors-only
python3 devtools/test_client_macos.py --configuration Release
python3 devtools/test_particles_macos.py --configuration Release --with-blobulator
```

Repeat these commands with `Debug` for that configuration. For an Xcode GUI
build, run `devtools/build_client_macos.py --configuration Debug --prepare-only`
(or `Release`) before building the matching client configuration. The optional
`--errors-only` flag suppresses compiler warnings only for that build invocation;
the standalone CPU tests retain normal warning settings.

Both configurations build an x86-64 `client.dylib`. The client fixture loads it
with immediate symbol binding, resolves `VClient016`, render-target, prediction
and shared-appsystem interfaces, rejects an unknown interface, and enumerates
270 unique network classes including the Portal player and projected wall.
Its shared-system declarations request `VSoundEmitter003` and
`SceneFileCache002`. The fixture exits normally with the module still loaded,
so static destruction is exercised too.

That exit exposed a particle-manager lifetime bug: the legacy client manager
could uncache sheets after the newer static manager's members had been
destroyed. The newer manager now clears its global pointer when it is destroyed,
and the legacy manager checks that pointer before uncaching. Both load tests
now complete normal process teardown without a crash. The real particle CPU
tests also pass with Blobulator registration and binary/text PCF simulation.

The separate local-message test checks copied KeyValues messages with a real
pointer above 4 GiB, differences in the upper pointer bits, null sessions and
64-bit XUID preservation. It also checks the actual linked GCSDK clock against
system time. Both client fixtures pass without assertions in Debug and Release.
Build commands and dependency hashes are recorded in
`build/client-build/{Debug,Release}/report.json`; client test commands and exit
codes are in `build/client-tests/{Debug,Release}/report.json`.

This verifies client compilation, linking, module loading, factory registration
and process teardown before `Connect`/`Init`. Engine startup with this client,
rendering, maps, gameplay and live workshop/session migration remain unverified.

## Intel engine startup with the client

The existing isolated launcher probe can now stage the actual client too:

```sh
python3 devtools/test_stdshaders_macos.py --configuration Release --launcher --with-client
python3 devtools/test_stdshaders_macos.py --configuration Debug --launcher --with-client
```

`--with-client` includes matchmaking and places both GAMEBIN modules in the
sandbox's `portal2/bin`. Their loader-relative Steam/tier0/vstdlib dependencies
point at the same configuration's staged runtime. Asset-only GAME mirrors still
exclude the original `bin` directories; mutable configuration and platform files
remain in the temporary sandbox.

Both configurations load the client and return from its real `Connect` call
before reaching the absent `server.dylib`. The engine calls `ClientDLL_Load`,
`ClientDLL_Connect`, then `ServerDLL_Load`; the log includes the client's Steam
context activation followed by the server search. With no server factory, the
engine disconnects the client and appframework returns -1 (process exit 255).
The probe requires that exit and the missing-server diagnostic, rejects earlier
assertions and fatal engine errors, and fails on a crash or timeout. This is an
expected incomplete-startup result, not a successful game launch.

Logs and `launcher-result.json` are under
`build/stdshaders-tests/{Debug,Release}/with-matchmaking/with-client`. The shader
module checks still pass and the VCS audit still reports 277 matching counts;
GPU shader compatibility is not established by that audit.

Steam was not running during these probes; the client's Steam context reported
logged-on state 0. Online features are unverified. The aborted startup also
prints existing material-reference and Steam shutdown-trace warnings. Client
`Init`, shared-appsystem initialization, gameplay and a full engine shutdown
remain beyond this boundary. The next required game module is the Portal 2
server; the client also declares `SceneFileCache002` for later initialization.

## Initial Intel Portal 2 server compilation

Generate the server project with its existing GCSDK and PNG dependencies:

```sh
./devtools/bin/vpc /osx64 /portal2 +server +gcsdk +png /mksln server_osx64 /nop4add /force
xcodebuild -quiet -jobs 8 -project server_osx64.xcodeproj -scheme 'server (portal 2)' \
  -configuration Release -derivedDataPath build/xcode-intel \
  -destination 'generic/platform=macOS' CODE_SIGNING_ALLOWED=NO \
  GCC_WARN_INHIBIT_ALL_WARNINGS=YES build
```

The first shared AI/navigation header errors are fixed:

- `AI_TaskFailureCode_t` and `MakeFailCode` retain a complete pointer-sized value.
  The duplicate type declarations in component/navigation headers now include
  the authoritative task header. Built-in numeric failure codes are unchanged.
- The agent, NPC and behavior-channel save descriptions use real custom
  save/restore operations for that runtime value. Numeric failures still write
  exactly the original four-byte integer payload. Process-local diagnostic
  pointers are saved as `FAIL_NO_TARGET`, without changing the live failure;
  restore also discards out-of-range or negative legacy pointer-like integers.
  Emptying/restoring a field overwrites its full native width.
- Navigation visibility-pair hashing uses two `uintp` values and hashes their
  full size, retaining the original pointer-plus-opposite-area-ID mixing. The
  32-bit key stays eight bytes; the 64-bit key is sixteen. This follows the
  older local port's full-width approach without its pointer arithmetic.
- Debug entity callback checks now expect GNU member-function pointers to span
  two native pointer words, preserving the check on both 32- and 64-bit hosts.

The server's generated project input and generated Protobuf directory are
ignored alongside the existing client equivalents.

```sh
python3 devtools/test_ai_taskfailure_macos.py --configuration Release
python3 devtools/test_ai_taskfailure_macos.py --configuration Debug
```

Both CPU fixtures compile the actual `game/server/ai_task.cpp` with the selected
configuration's generated server settings and normal compiler warnings. Unused
NPC task-registration functions are dead-stripped. Integer-only `ISave`/`IRestore`
test streams record the actual operations' four-byte payload; every other stream
API aborts if called. Tests cover a readable diagnostic pointer above 4 GiB,
every built-in numeric failure, path-failure classification, normalization of
pointer diagnostics, invalid legacy saved values, full-width restore/empty and
neighboring field guards. Commands and successful runtime results are in
`build/ai-taskfailure-tests/{Debug,Release}/report.json`. These are field-operation
tests, not an engine savegame round trip or live NPC behavior test.

The changed agent/NPC/behavior save-description translation units also pass
isolated syntax checks with their real server settings in both configurations;
those diagnostic checks suppress warnings. Reports and logs are in
`build/ai-taskfailure-tests/consumer-checks`. Navigation and callback changes
pass the generated server compilation; runtime navigation is unverified.

Both full server builds now pass the original shared-header errors and stop at
`game/server/triggers.cpp:4963`, where physics-wind noise derives a small value
by narrowing an object pointer to `int`. That path remains unchanged in this
stage. The server has not yet linked or loaded. Full-build diagnostics and
links to the successful checks are recorded in
`build/ai-taskfailure-tests/server-build-results.json`.

## Further Intel server pointer and cache fixes

Physics-wind noise now takes the object address modulo 15 at native width and
converts only the bounded result to `int`, keeping the resulting noise factor
in the intended 5..19 range. Dust-color initialization explicitly converts
the integer alpha to its existing eight-bit color channel. Neither path adds
a replacement physics implementation or changes the color storage layout.

`QueryCacheKey_t::ComputeHashIndex` had an array-indexing bug: it added the
address of `m_nOffsetMode` on every iteration. It now adds `m_nOffsetMode[i]`.
Matching keys therefore retain the same bucket when copied to another address.
The update-interval bit pattern is copied into a `uint32` with `memcpy`, keeping
the existing hash input without a type-punned float read. Cache matching,
tracing and asynchronous update algorithms remain as before.

The server's interned classname hash now hashes a native-width address. Global
and per-entity output lookup apply datamap offsets directly to byte pointers.
Water-touch events decode their integer contents-mask payload through `intp`;
the actual producers in `physics.cpp` pass the mask in the opaque event value.
The variant-to-string compile-time check expects pointer-sized `string_t`,
following the local older port; its formatting and save descriptions are
unchanged. The Debug think-callback check also expects the GNU/PS3
member-function-pointer representation to span two native pointer words,
consistently with the earlier server touch/use/blocked checks.

```sh
python3 devtools/test_querycache_macos.py --configuration Release
python3 devtools/test_querycache_macos.py --configuration Debug
```

Both Intel CPU fixtures compile the actual query-cache and base entity-list
sources with the generated server settings and normal compiler warnings. They
use a real, empty `CBaseEntityList`; no live entities, traces or update jobs are
created. Unused trace/update functions are dead-stripped, while the actual
hashing, matching and cache ConVar remain linked.

Tests pass without assertions for keys with one, two and three active points,
32 heap copies per key above 4 GiB, every active offset mode, ignored inactive
slots, and distinct trace masks that intentionally share a bucket. Commands
and successful runtime results are in
`build/querycache-tests/{Debug,Release}/report.json`. Wind simulation, dust
rendering, live entity-output lookup, water events and full cache tracing are
unverified. A separate Release regression check reproducing the older fork's
pointer-width-only array cast fails at the copied-key hash check as expected;
its diagnostic is in `build/querycache-tests/Release/before-fix/report.json`.

Both full server configurations now compile all seven changed translation
units and stop at `game/server/ai_squad.cpp:128`. Its `DEFINE_BITSTRING` macro
in `game/shared/saverestore_bitstring.h` initializes the datamap's integer
offset with an unconverted `size_t` from `offsetof`, which C++11 rejects.
That save-description macro remains unchanged in this stage. The server has
not yet linked or loaded. Full-build diagnostics, current object timestamps,
source hashes and test-report references are stored in
`build/querycache-tests/server-build-results.json`, with copies of both build
logs alongside it.

## Intel bitstring save/restore metadata

`DEFINE_BITSTRING` now delegates to the existing `DEFINE_CUSTOM_FIELD` macro,
so its datamap offset uses the same explicit integer conversion as other custom
fields. The field type, count, save flags and typed operations are unchanged.
The AI squad's bitstring save description now compiles for x86-64.

Field-operation tests also exposed a restore bug shared by the older local
port: the backend computed `readSize` for the destination capacity but passed
the larger stream word count to `ReadInt`, then tried to skip those excess
words again. Restore now reads only `readSize` into the field and consumes
the remaining words once. The existing Debug assertion for an undersized
fixed destination remains active. Zero-bit variable fields are now recognized
as empty without calling the bit-vector empty check on absent storage.

```sh
python3 devtools/test_bitstring_saverestore_macos.py --configuration Release
python3 devtools/test_bitstring_saverestore_macos.py --configuration Debug
```

Both Intel CPU fixtures use the actual bit-vector types, metadata macro and
save/restore templates with the generated server settings and normal compiler
warnings. Integer-only `ISave`/`IRestore` test streams record the count and
32-bit payload words and abort on unexpected API calls. The tests exercise:

- A real datamap owner above 4 GiB, the squad-sized 32-bit field, exact saved
  words, typed operations and neighboring field guards.
- Equal and larger fixed destinations, and variable fields with 0, 1, 31, 32,
  33, 65 and 257 bits, including resize, empty detection and clearing.
- A large variable field with 65,537 bits and a following stream marker that
  verifies each restore consumes exactly its own payload.
- In Release, a 96-bit stream restored into a 32-bit field, preserving the
  adjacent guards and following marker. Debug skips this incompatible-size
  input because its original size assertion is intentionally retained.

Both fixtures pass without assertions. Before the backend fixes, the Release
fixture failed its stream-boundary check; that executable, header snapshot
and expected failure diagnostic are retained under
`build/bitstring-saverestore-tests/Release/before-fix*`. Successful commands and
runtime results are in
`build/bitstring-saverestore-tests/{Debug,Release}/report.json`. These are
field-operation tests; a full engine savegame round trip remains unverified.

Both full server builds now compile `ai_squad.cpp` with the final header and
stop at the same three errors in `ai_senses.cpp`. The sight iterator stores a
four-byte packed value in an opaque handle that is eight bytes on this target;
its size assertion fails, and sight/sound iteration also narrows opaque values
to `int`. Those iterator paths remain unchanged in this stage. The header's
other game consumer, `ai_basenpc.cpp`, passes isolated syntax checks in both
configurations with the real generated settings (warnings inhibited for those
diagnostic checks only).

The server has not yet linked or loaded. Full-build diagnostics, copies of
both build logs, current squad object timestamps, the header hash and runtime
and consumer-check report references are recorded in
`build/bitstring-saverestore-tests/server-build-results.json`.

## Intel AI senses iterator values

Sight and sound iterators keep their existing public opaque-handle types.
They carry local iterator values, not addresses of NPC or sound objects.
The private sight state is still the packed four-byte array/index/filter
record. Its helpers copy through a zero-initialized `uintp`, and iteration
reads/writes a local state value instead of aliasing the pointer object with
a smaller packed struct. Successful first/next results therefore initialize
the entire native handle. The end check compares the complete opaque handle
with the existing native `-1` marker.

Sound-list indices now convert through signed `intp` on their way into and
out of the opaque value. Index zero remains valid even though its handle
value is null; `SOUNDLIST_EMPTY` remains the sign-extended `-1` marker.
Array traversal order, filtering decisions and sound-pool lookups are
unchanged. No iterator value is written to a savegame or network format.
The private helper header is listed in the server VPC project.

```sh
python3 devtools/test_ai_senses_iterators_macos.py --configuration Release
python3 devtools/test_ai_senses_iterators_macos.py --configuration Debug
```

Both Intel CPU fixtures compile the actual helpers and public handle types
with the generated server settings and normal compiler warnings. They check
all array/filter encodings, cursor boundaries through the current entity
limit and `SHRT_MAX`, copied values after source overwrite, zeroed upper
bytes, guards around real iterator storage above 4 GiB, every valid sound-pool
index, index zero, signed integer limits and the existing end markers.
Successful commands and runtime results are recorded in
`build/ai-senses-iterator-tests/{Debug,Release}/report.json`.

These are iterator-value tests, not live NPC perception or sound-pool
iteration. No NPCs, traces or active sounds are created by the fixtures.

Both full server configurations now pass the iterator compilation and stop at
unconverted `offsetof` initializers in `ai_playerally.cpp` and
`saverestore_utlmap.h`. Release also reports an opaque obstacle-handle-to-`int`
conversion in `ai_planesolver.cpp`. Those paths remain unchanged in this stage.
An isolated compilation of the current Release `ai_senses.cpp` also succeeds
with the real generated settings; warnings are inhibited for that diagnostic
check only.

The server has not yet linked or loaded. Full-build diagnostics and log
snapshots, source/header hashes, the current Debug object, the isolated
Release compiler check and runtime-test report references are recorded in
`build/ai-senses-iterator-tests/server-build-results.json`.

## Intel map metadata and global obstacle handles

`DEFINE_UTLMAP` and `DEFINE_STDSTRING` now delegate to the common
`DEFINE_CUSTOM_FIELD` macro. Map-node value offsets use the same explicit
integer conversion as the other datamap helpers. Both save and restore now
describe the actual `KeyType_t` and `ElemType_t` byte sizes; the previous
`sizeof(KEY_TYPE)`/`sizeof(FIELD_TYPE)` expressions measured integer field-type
codes, including a four-byte size for a native eight-byte string key.
Field names, types, save flags, traversal order and insertion behavior remain
unchanged.

Global plane-solver obstacles use `CUtlFixedLinkedList`, whose indices are
native node addresses. Removal and both global-list loops now retain `intp`
indices throughout. The public opaque handle and invalid value are unchanged.

```sh
python3 devtools/test_utlmap_saverestore_macos.py --configuration Release
python3 devtools/test_utlmap_saverestore_macos.py --configuration Debug
python3 devtools/test_ai_obstacles_macos.py --configuration Release
python3 devtools/test_ai_obstacles_macos.py --configuration Debug
```

Both configurations pass the map/string field-operation fixtures without
assertions. They instantiate the real `CUtlMap` save/restore templates and
`std::string` operations. Metadata-driven test streams snapshot node fields
and strings to test native offsets, eight-byte keys, aligned embedded values
with scalar/array fields, sorted traversal, independent source storage, empty
maps, stream boundaries and neighboring owner guards above 4 GiB. These test
streams do not implement or verify the engine's savegame file codec. A Release
regression variant retaining the old field-type-code sizes, with its offset
conversions already repaired, fails the native key-size check as expected.

The obstacle fixtures compile actual `ai_planesolver.cpp`, initialize the real
math library and exercise the real global list. Native handles above 4 GiB
survive copying, middle-node removal, neighboring removals, node-storage reuse
and remove-all. Real segment queries verify blocking/unblocking and preserve
the existing nonblocking behavior of `AIMST_MOVE` suggestions. Both fixtures
pass without assertions. They do not instantiate an NPC or run the movement
solver's suggestion path.

Successful commands and runtime results are in
`build/utlmap-saverestore-tests/{Debug,Release}/report.json` and
`build/ai-obstacles-tests/{Debug,Release}/report.json`; the metadata regression
control is under `build/utlmap-saverestore-tests/Release/before-fix`.

Both configurations pass the changed source/header compiler checks. An isolated
Release compile also validates the current `ai_playerally.cpp` using the real
generated settings (warnings inhibited for that diagnostic check only).
Both full server builds now stop at `ai_networkmanager.cpp:1150`:
`ThreadedBuildJob` returns `unsigned int`, while
the existing `CreateSimpleThread` API expects a native-width `ThreadFunc_t`
return value. That worker remains unchanged in this stage. The server has not
yet linked or loaded. Full-build diagnostics and log snapshots, current
consumer objects, source/header hashes and runtime-report references are in
`build/utlmap-saverestore-tests/server-build-results.json`.

## Intel server source compilation and response-rule link boundary

The AI graph worker now declares and defines a `uintp` return value, matching
`ThreadFunc_t` without a function-pointer cast. Its mutex, graph-building body,
completion state and zero return value are unchanged.

A diagnostic scan of the remaining Release translation units identified six
more source files with errors. Those fixes preserve the existing behavior:

- Hint indices and path-node tokens convert through signed `intp`; enemy-memory
  map iterators use unsigned `uintp` before converting to their existing
  eight-bit map index. End markers retain their signed/unsigned conventions.
- The two single-argument route-failure calls explicitly select the native-width
  `AI_TaskFailureCode_t` overload instead of competing with the boolean overload.
- Lead flags explicitly convert to `unsigned`. The standoff default's implicit
  conversion from `1.5` to a boolean is written as `true`, retaining its old
  value and all remaining defaults.
- The movement solver's local `round` helper has a distinct name so it does not
  conflict with the current C++ library. Desktop rounding retains the original
  `int(f + 0.5)` calculation; the PS3 path still delegates to its SDK function.

```sh
python3 devtools/test_ai_movesolver_macos.py --configuration Release
python3 devtools/test_ai_movesolver_macos.py --configuration Debug
```

Both Intel runtime fixtures compile actual `ai_movesolver.cpp` with normal
compiler warnings and link the existing native math/tier libraries. They
initialize the real math library and pass without assertions: empty input,
all 360 unregulated integer directions, competing suggestions, blocked paths,
regulation insertion/clearing, preservation of caller input, arc widths around
rounding-bin boundaries and angle wrap. No NPC, world trace or debug rendering
is exercised. Commands and successful results are under
`build/ai-movesolver-tests/{Debug,Release}`.

All seven changed C++ translation units also pass current-source code generation
in both configurations with the real generated settings; those diagnostic
checks inhibit warnings. The original 54-source scan and the fourteen successful
current-source checks are referenced in `build/server-ai-native-checks/report.json`.

Both full generated Portal 2 server targets now reach the linker. The source
inventory matches compiler objects and dependency files for all 657 source
entries in Debug and Release, including Xcode's hashed object names. Linking
stops because `lib/public/osx64/responserules_runtime.a` is absent. This checkout
has response-rule headers and a Windows import/archive library, but no runtime
source directory or VPC implementation at the path named in `projects.vgc`.
The local CS:GO source checkout has runtime sources; its three public response
headers match after newline normalization, while internal headers need further
compatibility review. No runtime source has been imported in this stage.

The external-archive audit also confirms that the fourteen existing shared
server archives currently match Debug products, while Release needs matching
publication before a successful link/load check. This is the same shared-path
constraint already handled for the standalone client. The server DLL has not
yet linked or loaded; live graph rebuilding and NPC perception remain unverified.

Full-build diagnostics and log snapshots, the source inventory, archive audit,
source hashes and compiler/runtime report references are recorded in
`build/server-ai-native-checks/server-build-results.json`.

## Response Rules runtime and Intel server linking

`responserules/runtime` now supplies the missing implementation from the local
CS:GO checkout. Its original file hashes and local changes are recorded in
`responserules/runtime/upstream.json` and `UPSTREAM.md`. The public response-rule
headers match after newline normalization; internal header differences do not
change layouts. The imported implementation uses this repository's Portal 2
headers. No response functionality is replaced with stubs.

The imported parser needed an EOF check in `ParseResponse`: a file ending in a
response group otherwise loops indefinitely. The fixture covers that case in
an include file, using the real filesystem and the imported parser/matcher.
Its standalone host supplies tokenization, command-line access and a seeded
real random stream; game precaching and response playback are not exercised.

```sh
./devtools/bin/vpc /osx64 +responserules_runtime /mksln responserules_osx64 /nop4add /force
./devtools/bin/vpc /osx64 /portal2 +server +gcsdk +png +responserules_runtime /mksln server_osx64 /nop4add /force
python3 devtools/build_server_macos.py --configuration Release --errors-only
python3 devtools/test_responserules_macos.py --configuration Release
python3 devtools/test_server_macos.py --configuration Release
# Repeat the three Python commands with --configuration Debug.
```

Generate the server project with both `+gcsdk` and `+responserules_runtime` so
VPC resolves them as native target dependencies in the selected configuration.
Build all fourteen other server archive dependencies first. The server helper
reads the actual generated link phase and publishes configuration-matched
archives to the shared `lib/{public,common}/osx64` paths, checking their SHA-256
hashes before and after the build. `--prepare-only` only publishes dependencies;
`--errors-only` suppresses compiler warnings for that invocation. The helper
rejects concurrent server-helper invocations. Run configurations, client builds
and direct Xcode builds sequentially: their published archive paths and
DerivedData are shared. Reports are under `build/server-build/{Debug,Release}`.

The standalone response tests check script includes, required speaker/concept
criteria, a numeric threshold and weighted rule scoring, unmatched queries,
`matchonce`, sequential response exhaustion, and copying/redirecting world
contexts while preserving values and weights. They retain normal compiler
warnings and check for zero runtime assertions, including host shutdown.
Commands and results are under `build/responserules-tests/{Debug,Release}`.

The complete Intel server now links. Its isolated load fixture uses immediate
symbol binding, queries `ServerGameDLL005`, entity/client interfaces and shared
appsystem declarations, and checks 236 registered server network classes,
including the Portal player and projected wall. It exits normally while keeping
the module loaded, like the launcher. Reports are under
`build/server-tests/{Debug,Release}`. This establishes module loading before
`DLLInit`, not map loading or gameplay. The shared declarations require
`soundemittersystem / VSoundEmitter003` and `scenefilecache / SceneFileCache002`;
the scene cache and actual engine/server initialization still need verification.

## Intel scene cache and combined game-module startup probe

`scenefilecache` builds from its existing source and exports `SceneFileCache002`
in Debug and Release. No replacement cache implementation or scene-data format
conversion is needed. Generate its tier dependencies in the same project so
the static libraries and runtime producers use the selected configuration:

```sh
./devtools/bin/vpc /osx64 +tier0 +tier1 +vstdlib +interfaces +scenefilecache /mksln scenefilecache_osx64 /nop4add /force
xcodebuild -quiet -jobs 8 -project scenefilecache_osx64.xcodeproj -scheme All -configuration Release -derivedDataPath build/xcode-intel -destination 'generic/platform=macOS' CODE_SIGNING_ALLOWED=NO GCC_WARN_INHIBIT_ALL_WARNINGS=YES build
python3 devtools/test_scenefilecache_macos.py --configuration Release
# Repeat build and test with --configuration / -configuration Debug.
```

The fixture uses the real filesystem and cache DLL. A separate Python reader
decodes the VSIF v3 image layout and Valve LZMA payloads using `struct` and
Python's LZMA decoder. It compares all bytes of 69 scenes referenced by the
local Portal 2 scripts: 67 compressed and two raw scenes, including summaries
and sound-table references. Two synthetic entries also cover both compression
paths. Checks include exact sizes, bounded prefix reads with surrounding
canaries, case/slash/extension normalization, missing lookups, shutdown and
reloading. Both configurations pass without runtime assertions. This tests
cached scene data, not choreography playback or audio rendering.

The real-image mount exposes only the independently decoded base
`portal2/scenes/scenes.image`. Mounting the entire `portal2` directory would
automatically add DLC overrides and compare different revisions. References,
image hashes and successful reports are under
`build/scenefilecache-tests/{Debug,Release}`; original game assets are read only.

Connecting the real matchmaking framework without a Steam user exposed an
existing null dereference in `PlayerLocal` construction. `OnGameUsersChanged`
now checks `SteamUser()` after clearing old players, and disables friend updates
while no user exists. It keeps the player list empty rather than synthesizing
an identity. The real-manager regression sends repeated profile-change events
before Steam initialization, and passes with the existing GCSDK/wire checks in
both configurations:

```sh
python3 devtools/test_matchmaking_macos.py --configuration Release
python3 devtools/test_matchmaking_macos.py --configuration Debug
```

The server fixture also accepts `--with-client`, loading the client first and
then the server with the engine's actual `dlopen(..., RTLD_NOW)` scope. This
initially passed in Release but exposed a Debug crash during Protobuf static
initialization (`OnShutdown` / `InitGeneratedPool` / `MutexLock`). The individual
module checks from the preceding stage did not exercise this coexistence case.
That failure led to the static-runtime isolation fix in the next section.

After the Steam-user guard, the initial Release probe advanced through the
shared appsystem group into `Host_Init` and `CEngineVGui::Init`, then stayed in
`VPanel::SetParent` during console parenting until timeout. This exposed the
integer parent interface addressed in the next section.

```sh
python3 devtools/test_server_macos.py --configuration Release --with-client
# The original Debug reproducer, now passing after the isolation fix:
python3 devtools/test_server_macos.py --configuration Debug --with-client
# Complete-module startup/quit probe:
python3 devtools/test_stdshaders_macos.py --configuration Release --launcher --with-server
```

`--with-server` stages matching client/server DLLs and the scene cache in the
existing asset sandbox. It requires a queued echo marker and clean quit after
initialization, and reports crashes, assertions and timeouts as failures. Logs
and results live under the existing `stdshaders-tests` hierarchy in a separate
`with-server` directory. Cache/module checks alone do not establish engine
initialization, menu rendering or map loading; use the complete-module probe.

## Static Protobuf isolation and native startup interfaces

The Intel Protobuf runtime now uses `-fvisibility=hidden` and
`-fvisibility-inlines-hidden`, matching VPC's engine-library settings. Each DLL
owns its static Protobuf globals and inline initialization helpers. Previously
the exported weak helpers could be coalesced between client and server while
their shutdown/descriptor state remained separate, causing Debug to dereference
an uninitialized mutex. The vendored Protobuf version and wire format are
unchanged. The setup helper records configure settings and cleans old objects
when they change; unchanged settings reuse existing objects.

The combined server fixture can now load matchmaking, client and server in the
engine's actual order and loader scope. It also checks that none of these DLLs
exports Protobuf symbols. Both configurations pass, including the original
packet, protocol, profile, client-class and server-class checks:

```sh
python3 devtools/test_server_macos.py --configuration Debug --with-matchmaking
python3 devtools/test_matchmaking_macos.py --configuration Debug
python3 devtools/test_client_macos.py --configuration Debug
# Repeat with --configuration Release.
```

The next startup fixes preserve native handles and keep shared interfaces
consistent:

- `IGameConsole::SetParent` and all four implementations take `vgui::VPANEL`
  instead of `int`. Rebuild both engine and client to use the same signature.
- `OnRequestFocus` sends safe VGUI handles and resolves them back to native
  panels before dispatch. The `MESSAGE_FUNC_HANDLE_HANDLE` macro, dispatch case
  and sender conversion come from [`Elc3r/source-engine`](https://github.com/Elc3r/source-engine) at `158e32ae`.
  This retains the existing handle lifetime checks and avoids putting raw
  64-bit panel addresses into integer KeyValues fields.
- OSX64 engine builds now match the existing client exclusion of PuzzleMaker.
  Its sources are missing from this tree. The flag changes the `IBaseClientDLL`
  vtable; previously the engine called the absent `PuzzleMakerRequestQuitGame`
  slot when processing `quit`. Other platform conditions remain as before.
- MP3 source construction and startup-data reads use `FileBinaryHandle_t` for
  their file handles. Two `int` locals truncated real filesystem pointers; Debug
  consistently stopped when its sound-cache build reached the first MP3. The
  constructor also tests the actual null invalid-handle value from the reader.
- Config execution saves its queue boundary as `CommandHandle_t`, matching the
  pointer-based command list. An `int` copy lost upper bits, causing nested
  `exec` calls to run past their original queue boundary and assert in Debug.
- Data-table integer variants and their standard send/receive proxies use
  exactly 32 bits. The old `unsigned long` receive store overwrote neighbouring
  client fields on LP64, as the engine's existing Debug data-table test exposed.
  The variant/proxy corrections follow [`Elc3r/source-engine`](https://github.com/Elc3r/source-engine). Float bit
  serialization also uses a four-byte representation copied with `memcpy`;
  the legacy reader now uses its bounded 32-bit read. Wire widths are unchanged.
  The Debug data-table self-test remains enabled and now also checks unsigned
  boundary values and canaries around proxy destinations and variant storage.
- Packed buffer block copies advance by four-byte words, rather than host
  `unsigned long` size. This fixes skipped input bytes and overwritten output
  in data-table strings. Both bit readers also keep `Long`/`Float` at 32 wire
  bits and `LongLong` at two 32-bit words. Public `long` method signatures remain
  unchanged; the wire width is independent of the host type's size.

Regenerate the engine project with the native dependency command from the
engine section above, including `/force`. For each configuration, prepare
Protobuf, rebuild matchmaking, then engine, server and client. Use the existing
configuration-matching helpers for the game DLLs:

```sh
python3 devtools/setup_protobuf_macos.py --configuration Debug
xcodebuild -quiet -jobs 8 -project matchmaking_osx64.xcodeproj -scheme All -configuration Debug -derivedDataPath build/xcode-intel -destination 'generic/platform=macOS' CODE_SIGNING_ALLOWED=NO GCC_WARN_INHIBIT_ALL_WARNINGS=YES build
xcodebuild -quiet -jobs 8 -project engine_osx64.xcodeproj -scheme All -configuration Debug -derivedDataPath build/xcode-intel -destination 'generic/platform=macOS' CODE_SIGNING_ALLOWED=NO GCC_WARN_INHIBIT_ALL_WARNINGS=YES build
python3 devtools/build_server_macos.py --configuration Debug --errors-only
python3 devtools/build_client_macos.py --configuration Debug --errors-only
```

Run the configurations sequentially because publication paths and DerivedData
are shared. The startup fixture now checks actual engine/client compiler
responses for matching PuzzleMaker flags before making virtual calls across
`IBaseClientDLL`. Its complete-module probe enables the existing `-profile`
instrumentation and preserves `timestamped-*.log`, including the last startup
checkpoint, beside the launcher log/result. This distinguishes initialization
progress from a successful queued echo and clean process exit.

Console output is captured with `-condebug -conclearlog`, separately from stdout,
so the queued marker and runtime assertions are checked in both streams.
Assertion detection includes native source-file/line diagnostics: custom
`AssertMsg` text does not necessarily contain `Assertion Failed:`. Each run's
detected assertion lines are recorded in `launcher-result.json`. The
success return is compiled from `common/engine_launcher_api.h` into
`runtime-constants.json`: Source's `RUN_OK` is currently **3**, not Unix status 0.
Only that value plus execution of the queued marker counts as a successful
startup/quit probe. The Debug timeout allows up to 300 seconds for a fresh
sound-cache build; Release allows 120 seconds.

The tier1 fixture checks exact IEEE float wire bytes at all 32 starting bit
offsets and reads them through both readers. Cases include negative zero,
subnormal values, infinities and a NaN payload. Raw copies also cover all source
and destination byte alignments, partial bytes, word boundaries and surrounding
canaries; explicit reference bytes check the 32/64/32-bit Long/LongLong/Float
wire layout:

```sh
python3 devtools/test_tier1_macos.py --configuration Debug
python3 devtools/test_stdshaders_macos.py --configuration Debug --launcher --with-server
# Repeat with --configuration Release after rebuilding its dependencies.
```

Both configurations now pass the complete-module startup/quit probe with no
runtime assertions. The profile logs confirm completion of server `DLLInit`,
client `Init` and game-system `PostInit` before the queued echo and normal
`RUN_OK` exit. Rebuild matchmaking too: besides engine and the game DLLs, it is
the other staged module that contains its own packed-buffer implementation.

This verifies initialization and exit with the real game data. Menu rendering,
GPU shader compatibility and map loading are outside this probe's scope.
Shutdown still logs
nonfatal resource/cleanup warnings (including three remaining VGUI panels in
Debug); passing this probe does not establish leak-free teardown.

## Intel BSP displacement records and the first map-loading crash

A separate manual Release run of `472652ee` rendered the real OpenGL main menu,
including Czech text and the background movie. Starting `sp_a1_intro1` then
crashed in `CCoreDispInfo::GenerateDispSurfNormals`, while loading collision
displacements. The macOS crash report and an LLDB reproduction identify the
same invalid access; this was not simply a slow map load.

`ddispinfo_t::m_AllowedVerts` now uses `uint32`, following
[`Elc3r/source-engine`](https://github.com/Elc3r/source-engine) at `158e32ae`. This is a disk-format bitmask with ten
four-byte words. An LP64 `unsigned long` expanded each record from **176 to
216 bytes**, changing the loader's record count and offsets. The actual first
map has a 1,936-byte displacement lump: eleven valid records, rather than eight
misaligned records plus a remainder. Reading with the old stride produced
invalid displacement powers and out-of-bounds vertex accesses.

A compile-time assertion fixes the disk record size at 176 bytes. Collision
loading also rejects incomplete records and powers outside the supported range
before allocating or indexing displacement vertices. The existing engine-base
fixture checks two independent disk records and high-bit vertex masks, and can
validate every displacement in a real, loose, uncompressed BSP:

```sh
python3 devtools/test_engine_base_macos.py --configuration Debug --bsp ../game/portal2/maps/sp_a1_intro1.bsp
python3 devtools/test_engine_base_macos.py --configuration Release --bsp ../game/portal2/maps/sp_a1_intro1.bsp
```

Both configurations pass all eleven real records, including vertex/triangle
bounds. Rebuild engine, the vphysics wrapper and both game DLLs for each
configuration with the existing VPC projects and configuration-matching helpers.

The Release map probe for this BSP stage passes `CollisionBSPData_LoadDispInfo`
and the remaining BSP lumps. It stops later in model loading:
`StudioHdrLookupSurfaceProps` calls `CPhysicsSurfaceProps::GetSurfaceIndex`
with an invalid bone surface-property string. At that stage, the studio-model
disk structures still contain host-sized `long` fields and embedded native pointers. Their
native header is 440 rather than 408 bytes. A checked, extracted `error.mdl`
contains one bone at byte 664; the current native fields instead interpret that
as 664 bones starting at zero. Their binary layout and runtime pointer storage
need a separate port; this stage
does not change them or substitute missing model/physics behavior. The map has
**not** reached playable state. Diagnosis, LLDB traces and build/test results
are saved under the ignored `build/map-porting` directory.

## Intel studio model disk layouts and runtime pointers

MDL checksums, VVD/VSI checksum/flag fields, VTX checksums and PHY checksums now
use `int32`, independent of the host's `long`. Compile-time assertions preserve
the original record sizes: MDL 408, secondary MDL header 256, VVD 64, VSI 32,
textures 64, models 148 and meshes 116 bytes. VTX and PHY headers are 36 and 16
bytes respectively, checked by the regression fixture.

The pointer-storage approach follows [`Elc3r/source-engine`](https://github.com/Elc3r/source-engine) at `158e32ae` while
retaining this tree's Portal 2 fields and methods. On 64-bit hosts, the four
old pointer slots in the main MDL header remain four-byte placeholders. Full
native pointers occupy reserved secondary-header bytes and are accessed with
`VirtualModel`, `AnimBlockModel`, `VertexBase` and `IndexBase` getters/setters.
The reserved-word count shrinks to preserve the secondary header's size.
Non-null pointer storage requires a secondary header; it fails explicitly if
one is absent instead of truncating the pointer. The original 32-bit storage
and access behavior remain available on 32-bit builds.

Texture, model and mesh records retain four-byte disk alignment and their
original strides, using spare fields for additional native pointer bytes.
A mesh stores a relative offset to its own reserved full-width model-pointer
slot. That slot is read with `memcpy`: an instrumented test caught an unaligned
eight-byte pointer dereference in the donor-style getter. Runtime pointer
assignments preserve the main disk header and secondary-header metadata;
relocation tests verify that copied records still resolve their pointers.
Engine, cache, game, tier3 and tool consumers use the same accessors, and the
byte-swap descriptors match the adjusted reserved regions.

The fixture reads real Steam assets from loose files or CRC-checked VPK entries
without changing the original game data. It validates bone and surface-property
strings, table bounds/strides, matching MDL/VVD/VTX/PHY checksums, and native
pointer round trips above 4 GiB. Extracted assets and reports remain ignored:

```sh
python3 devtools/test_studio_macos.py --configuration Release --sanitize-alignment \
  --model models/error --model models/props/metal_box \
  --model models/npcs/personality_sphere/personality_sphere
# Repeat with --configuration Debug.
```

Both instrumented configurations pass the three models, including Wheatley's
56 bones and three meshes. Logs are under `build/studio-tests/<configuration>`;
alignment instrumentation has its own `alignment` subdirectory.

After the model-layout port, the real first-map probe loads the prop model
dictionary and reaches static-prop insertion. This exposed private voxel-tree
indices that still narrowed pointer-backed fixed-list nodes to `int`. Those
fields, hash values and traversal locals now use `intp`, following the donor's
spatial-partition changes. This checkout also distinguishes compact fast-hash
handles from pointer-backed fixed-hash handles: voxel references use the actual
`UtlHashFixedHandle_t`, rather than the unrelated 32-bit `UtlHashFastHandle_t`.

The engine-load fixture has an optional `--spatial` mode. It calls the real
partition interface, initializes both trees, inserts 1,024 multi-voxel entities,
moves/hides/unhides/removes them, then checks reuse after reinitialization. It
does not replace the implementation or require full engine initialization:

```sh
python3 devtools/test_engine_load_macos.py --configuration Release --spatial
# Repeat with --configuration Debug.
```

The next graphical probe finishes prop insertion and renderer level
initialization, then reaches client sign-on. It exposed an EHandle schema
mismatch: the receive helper inferred `DPT_Int64` from the eight-byte native
handle storage, while the server advertised a logical integer ID. Both EHandle
helpers now explicitly declare the existing 32-bit wire representation and
retain the custom proxies that read/write the native handle. Native handle
storage and array strides are unchanged. Client/server load fixtures inspect
the real `DT_BaseEntity/m_hOwnerEntity` metadata and require `DPT_Int` on both
sides before initialization; the old receive DLL fails this check. Custom
`moveparent` receive declarations use the EHandle helper with their existing
proxy as well. The combined fixture checks 2,855 shared property declarations,
including nested tables. It skips uninitialized array-element templates and
uses the engine's first-name-match rule when resolving receive properties.
This verifies declared types before DLL initialization, not packet decoding or
successful map sign-on; those still require the graphical map probe.

The EHandle-fixed map probe reaches sign-on state 6 and `Map Load Complete`,
then exposes a separate local-transfer crash. Explicit datatable routes use an
all-ones pointer as an unresolved cache sentinel; the old comparisons only
recognized `0xffffffff`. They now compare against `(uintp)-1`, matching the
pointer-sized initialization, as in the older port's `dt_stack.h`.
The shared engine fixture exercises the production route resolver with
uncached/cached paths, a shared parent and a null child. The old header fails
the test; the fixed header passes in Debug and Release. This is a route-cache
regression test, not a substitute for the full local entity-transfer path.

After the route fix, the native Release map probe visibly renders the motel
room in `sp_a1_intro1`, with world textures, lighting and prop models. It then
exposes another pointer-index narrowing in `CL_FireEvents`: the fixed linked
list uses pointer-sized indices, but its traversal locals were `int`. The
traversal and diagnostic slot parameter now use `intp`, following the older
port. Debug event output uses `%p` so the diagnostic does not narrow the node
handle or pass a pointer-sized integer to an integer format specifier.

The final Release probe with all of these fixes reaches sign-on state 6 and
`Map Load Complete`, renders the motel room, lighting, models and Czech
subtitles, and responds to Escape by opening the pause menu and returning to
the scene. The former event-list crash no longer occurs during this short
probe. LLDB is detached cleanly and the isolated game instance remains running.
Debug and Release builds and regression checks pass; graphical verification
here covers Release only. It does not establish full gameplay, movement,
save/load, later maps or Portal 2 physics compatibility.

At that stage, remaining runtime issues included voice WAV playback failing
with `Can't create mixer` (the runtime also lacked `vaudio_miles`), some missing
materials and the previously documented provisional vphysics extensions.
The MP3 speech stage below addresses that voice playback failure.
No additional physics stubs were introduced by this stage. Commands, build
results, model checks, source/product hashes and debugger logs are saved under
ignored `build/studio-porting`; `verification-final.json` records this probe's
scope and outcome.

## Intel MP3 speech decoding

The Steam `sound/vo/announcer/openingexercise01.wav` and `02.wav` assets are
raw MP3 streams despite their filenames. The previous native runtime could
play PCM audio but could not create these MP3 mixers because it had no
64-bit `vaudio_miles` provider.

macOS x86-64 now loads `vaudio_minimp3` through the existing `VAudio002` ABI.
Other platform selections retain the Miles project. VPC's native project
selection and the `port`/`everything` groups include the new provider. The minimp3 headers and
CC0 license are copied unchanged from [`Elc3r/source-engine`](https://github.com/Elc3r/source-engine) at
`158e32ae`, with hashes in `thirdparty/minimp3/source-reference.json`.
The wrapper retains Portal 2's complete interface; its Miles device entry
points report that a Miles device is unavailable. The macOS engine continues
using its existing AudioQueue device and only calls the MP3 decoder methods.

Each decoder owns its stream buffers and releases them on failure and normal
teardown. Providers are heap-owned because `S_Shutdown` deletes them before
unloading the module. Reads preserve the signed byte-offset callback ABI,
coalesce short input reads, and bound PCM output to complete frames. Saved
positions use consumed compressed bytes rather than the input read-ahead
cursor or decoded sample indices. Rewind restores the initial audio offset
and encoder delay for ID3/Xing-tagged MP3 files.

```sh
./devtools/bin/vpc /osx64 +tier0 +tier1 +interfaces +vstdlib +vaudio_minimp3 \
  /mksln vaudio_minimp3_osx64 /nop4add
xcodebuild -project vaudio_minimp3_osx64.xcodeproj -scheme All \
  -configuration Release -derivedDataPath build/xcode-intel \
  -destination 'generic/platform=macOS' CODE_SIGNING_ALLOWED=NO build
python3 devtools/test_vaudio_minimp3_macos.py --configuration Release
# Repeat the build and test with Debug, and rebuild engine for each configuration.
```

The test uses an independent installed FFmpeg CLI (`--ffmpeg` can select it)
to generate reference PCM and a tagged stereo fixture. Actual Steam speech
is extracted into ignored build output with VPK length/CRC checks; game data
is unchanged. Both configurations decode both voices and the stereo fixture
with the same sample counts as FFmpeg and a maximum PCM difference of one
16-bit quantization step. The fixture also exercises partial reads, bounded
output, EOF, invalid input, compressed-byte seeks, rewind and normal provider
and module teardown. Reports and decoded samples remain under
`build/vaudio-tests/<configuration>`.

The Release first-map probe loads the new provider and the native AudioQueue
device, reaches `Map Load Complete`, and starts active sound channels for
`openingexercise01` through `08` without the former mixer-creation failure.
`snd_showstart` diagnostics are emitted after successful mixer creation;
these are actual active-channel reports, not merely requested sound events.
The isolated probe uses `sv_cheats 1` only to enable that diagnostic cvar.
Logs and the verification report remain under ignored `build/audio-porting`.
This change covers in-game MP3 sounds; the separate, unavailable Speex voice-chat
codec is not provided by this module, and existing physics limitations remain.

## Native dirty-entity lists and +use targeting

The first-room bed hint can be visible while pressing E does nothing. A native
probe confirmed the `+use` binding and `IN_USE` bit reached the server, and a
direct diagnostic `Use` input fired the bed's original map outputs. However,
normal traces skipped the button and the surrounding-entity query was empty,
even immediately above the unlocked button's valid collision bounds.

The lazy spatial update queue is `CTSListWithFreeList<CBaseHandle>`. Its head
contains a native pointer followed by depth and ABA-sequence fields. On LP64,
the old eight-byte head publication only covered the pointer. The constructor
did not clear the depth, and push/pop/detach did not atomically update it. In a
statically zeroed dirty queue, `Count()` consequently stayed zero and the
pre-query callback skipped entity collision updates.

On POSIX 64-bit targets, `CTSListBase` now uses a complete 16-byte head with
16-byte alignment, acquire snapshots and an acquire/release compare-and-swap.
The approach follows the older port's wider head, using compiler atomic
operations for full snapshots as well. The packed depth/sequence words are
unsigned, and complete replacement heads (including padding) are initialized.
The x86-64 fixture binary uses `cmpxchg16b`; no external atomic helper library
is needed. The existing 32-bit head and non-POSIX implementation remain on
their original publication path. This change concerns `CTSListBase`, not a
new implementation of the separate `CTSQueue` algorithm.

```sh
python3 devtools/test_tslist_macos.py --configuration Release
python3 devtools/test_tslist_macos.py --configuration Debug
```

The regression fixture initializes the list in poisoned storage, checks the
actual handle queue's depth, detach, reuse and empty pop, exercises 70,000
push/pop cycles across sequence wrap, and transfers 16,000 full-width pointer
payloads between four producers and four consumers, checking exactly-once
delivery. The original header fails the initialization regression. Reports
remain under `build/tslist-tests`; diagnostic traces remain under ignored
`build/interaction-porting`. All native modules that include this shared
header must be rebuilt together before running the engine.

After rebuilding the native modules, Debug and Release build/load/list/audio
checks pass. The Release probe repeats the former failed bed-target case:
a real E keystroke invokes `return_to_bed_button.Use`, fires its original
outputs and advances to the second wakeup with Wheatley's dialogue. For this
controlled comparison, the test setup unlocks the button and uses noclip only
to place the player at the same isolated test position; it does not manually
fire `Use` or `Press` in the fixed run. This verifies normal key-to-target
activation, not a complete unassisted tutorial or locomotion/physics run.
Temporary diagnostic statements are removed. Key bindings, map data, and the
button's interaction/output implementation are unchanged. The prepared
Release app runtime contains the rebuilt, configuration-matched libraries.

## Intel savegame field widths

The shared datamap sizes for strings, model/sound names, entity pointers,
edict pointers and entity handles now describe their actual native types.
They describe memory, not serialized entity IDs. Four-byte sizes caused
`CRestore::EmptyFields` to leave the upper half of a previous string pointer
intact. Reusing `PhysObjectHeader_t` for a record with an omitted `modelName`
then passed that invalid pointer to the model-name lookup during autosave load.
The size correction follows the native-width approach in
[`Elc3r/source-engine`](https://github.com/Elc3r/source-engine), using the concrete types for strings and handles.

Handle-array save selection now advances by `EHANDLE` elements. Empty fields
and unread array tails use `Term()` rather than filling the native storage
with `0xFF`: on LP64, the eight-byte all-ones value differs from the handle's
32-bit invalid-index sentinel. Entity-reference records still use their
existing integer IDs. No field-type enum values or game-interface layouts
change.

The physics block's saved `pWorldObject` identity is described as an opaque
`FIELD_CHARACTER` array of `sizeof(IPhysicsObject *)` bytes, matching the native
pointer identities already saved by vphysics. This avoids truncating new
world-pointer identities to an integer. The named-field reader accepts shorter
legacy data after clearing the whole destination; bits omitted by an older
writer cannot be recovered. This change does not establish compatibility with
arbitrary original 32-bit physics save blocks.

```sh
python3 devtools/test_saverestore_fields_macos.py --configuration Release
python3 devtools/test_saverestore_fields_macos.py --configuration Debug
```

The fixture compiles unchanged field-management method definitions selected
from `game/shared/saverestore.cpp` in a minimal context, plus the real physics
block datamap. It checks full-width pointer clearing and save selection,
reused headers with omitted strings, native handle-array stride and invalid
sentinels, short-input handle clearing, global/unsaved fields and neighboring
guards. The minimal context returns zero entity IDs for its short-read test;
it is not a substitute for the game save codec. The old handle-selection
method fails the all-invalid-array regression with the corrected native sizes.

The Release game probe uses a separate copy of the prepared runtime and saves.
It loads the original failing `autosave.sav` on `sp_a1_intro2`, reaches an active
client, runs for ten seconds, writes a new named save and loads that save again.
Both restores complete, the second active client runs for another ten seconds,
and the game exits through `quit`. No wrong-field-size, restore-underflow or
bad-field-type diagnostics occur in this probe. This validates those two save
paths, not every campaign transition or save format. Logs and scripts are
under ignored `build/saverestore-fix/`; the prepared Release application's
server and client libraries are updated to the same tested binaries.

## Portal collision traces on Intel

Portal movement uses `IPhysicsCollision::TraceBoxAA` against clipped world-space
collision models near linked portals. The provisional implementation always
reported a miss, so this path could discard the floor below the player.
`TraceBoxAA` now follows the reference binary's optional AABB path rather than
returning `DidHit()` as the entry point's bool. Convex conversion respects
`bBuildAABBTree`; the native cache owns aligned per-ledge bounds and preserves
left-first order, fixed 1/32-unit bounds padding, candidate filtering and ray
shortening. No-tree calls return true even on a miss; tree calls return a
broadphase candidate flag. The precise hit remains in the output trace.
`SolveMeshIntersection` separately reports success and distance, so a valid
zero distance is no longer conflated with failure. Reconstruction provenance,
reference addresses, native adaptations and limits are recorded next to the
functions and in `vphysics/RECONSTRUCTION.md`.

The vphysics smoke fixture checks both dispatch paths using a world-space
compound floor with an opening, point and asymmetric hull sweeps, stationary
solid/clear states, root rejection, a bounding candidate that misses exact
geometry, and endpoint contact. It also checks 50/70/600-ledge traversal,
two-triangle cache use, serialization and cache destruction. The prior library
fails the no-tree miss-return regression. Debug and Release pass with the
reconstruction and with the existing gravity and physical floor-contact tests.
The VPC project includes `public/collisionutils.cpp` for the shared SIMD test;
regenerate it before rebuilding this change.

```sh
python3 devtools/test_vphysics_macos.py --configuration Release
python3 devtools/test_vphysics_macos.py --configuration Debug
```

The portal polyhedron cache also keeps relocation offsets at native pointer
width for both brushes and static props. Narrowing the offset to `int` could
leave copied vertex/edge/polygon pointers displaced by multiples of 4 GiB.
This fixes an identified LP64 defect in the geometry used during portal
activation. Other provisional Portal 2 physics extensions remain unsupported.

A Release `sp_a1_intro2` comparison activates the original orange/blue portals
and places the player at ten positions near their walls, using ordinary
movement/gravity after each placement. The original physics library produces
height oscillations and sinking; the fixed library stays at the same position
in all ten cases between the two-second and four-second samples. The same
rebuilt game DLLs are used on both sides of this comparison. A separate
`+forward` probe then walks through the linked pair, exits at the blue portal
and remains at a stable floor height after stopping. These controlled probes
use cheats for setup, not noclip; cheats are disabled afterward. They do not
certify the full campaign or every provisional physics extension. Evidence,
engine test scripts, and the final report remain under ignored
`build/portal-collision-porting`.

The reconstructed AABB implementation was then verified separately in Release
on `sp_a1_intro2`: all ten positions stayed fixed between two and four seconds,
and a forward-movement probe crossed the linked portals and settled on the
floor. The stationary repeat suppressed player movement inputs while keeping
normal collision and gravity active. Evidence for this implementation is under
ignored `build/traceboxaa-implementation`, distinct from the earlier adapter
comparison above. No live differential execution against the i386 binary was
performed.

## Bootstrap implementation

Compatibility changes in this directory affect VPC's private copies of tier0,
tier1, and vstdlib, not the engine's corresponding libraries. ARM64 profiling
uses monotonic nanoseconds with a matching 1 GHz timer scale. Pointer-based
handles retain their full width on 64-bit hosts.

`common/sse2neon.h` was copied unchanged from [`Elc3r/source-engine`](https://github.com/Elc3r/source-engine)
(HEAD `158e32ae`), retaining its original license and contributor notices.
It supplies the intrinsics referenced by the shared headers used by VPC.

## Intel Speex voice codec

`vaudio_speex` builds the existing bundled Speex 1.0.1 sources on macOS x86-64,
rather than linking the i386-only `source/osx/libspeex.a`. No codec sources are
imported from another engine. Other platform archive selections are retained,
and the `port` VPC group now includes this module.

```sh
./devtools/bin/vpc /osx64 +vaudio_speex /mksln vaudio_speex_osx64 /nop4add /force
xcodebuild -project vaudio_speex_osx64.xcodeproj -scheme All \
  -configuration Release -derivedDataPath build/xcode-intel \
  -destination 'generic/platform=macOS' CODE_SIGNING_ALLOWED=NO build
```

Use `Debug` for the other configuration. The product is `vaudio_speex.dylib` in
that configuration's products directory, also copied to `../game/bin`.
The native adaptations use `uintptr_t` for scratch-stack alignment and an
explicit signed-char cast preserving the original table byte `0x83`. The
wrapper no longer sends the encoder-only quality control to the decoder;
the encoded frame carries the decoding mode.

Debug and Release checks cover all five legacy quality settings (6/15/20/28/38
bytes per 160-sample frame at 8 kHz), continuous and fragmented input, final
padding, output bounds, decoding after reset and separate codec instances.
Independent Speex 1.2.1 accepts our packets, and our codec decodes its packets.
Higher-quality waveform checks account for decoder delay differences; these
checks do not establish bit-identical parity with the original i386 binary.
Local tests and evidence remain ignored under `tests/` and `build/vaudio-speex/`.
Microphone capture and an actual two-player voice conversation remain unverified.

A Release engine probe on `sp_a1_intro2` initialized the encoder and all five
receive-channel codecs, reached the map-ready marker and exited normally
(engine status 3), without the missing-codec warning. The prepared runtime
includes the library and the app's microphone usage description. VAC remains
disabled with `-insecure`; no microphone recording was started by the probe.
