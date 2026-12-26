# Windows x64 build experiment

This branch builds all 58 Release x64 Portal 2 runtime targets and boots
`portal2_win64.exe` into the main menu and real maps (e.g., `sp_a1_intro1`)
against an isolated copy of Steam Portal 2 assets. The current
checkpoint builds `tier0`, `interfaces`, `tier1`, `mathlib`, `vstdlib`, `tier2`,
`vpklib`, `filesystem_stdio`, `tier3`, `appframework`, `inputsystem`, `launcher`,
and the bootstrap `launcher_main` executable as AMD64 Release.
It also builds `bitmap`, `vtf`, `dmxloader`, `datacache`, `shaderlib`,
`materialsystem`, and `studiorender` in Release x64.
The DirectX checkpoint adds `bzip2`, `videocfg`, `shaderapidx9`,
`stdshader_dbg`, and `stdshader_dx9`.
The VGUI and localization checkpoint adds `localize`, `vgui_controls`,
`vgui_surfacelib`, `vgui_dll` (`vgui2.dll`), `vguimatsurface`, and
`matsys_controls`.
The audio, scripting, and scene cache checkpoint adds `soundemittersystem`,
`vaudio_minimp3`, `vaudio_speex`, `vscript`, and `scenefilecache`.
The physics checkpoint adds `hk_base`, `hk_math`, `ivp_compactbuilder`,
`ivp_physics`, `havana_constraints`, and `vphysics`.
The engine checkpoint adds `jpeglib`, `valve_avi`, and `engine`.
The game support checkpoint adds `blobulator`, `particles`, `bonesetup`,
`choreoobjects`, `raytrace`, `meshutils`, and `responserules_runtime`.
The matchmaking checkpoint adds `libprotobuf`, `gcsdk`, `matchmakingbase`, and
`matchmaking`.
The server checkpoint adds `server` (`game/portal2/bin/x64/server.dll`).
The client checkpoint adds `client` (`game/portal2/bin/x64/client.dll`,
58 targets total).
The original five core targets have also been tested in Debug.

## Reproduce

From the repository root, with Visual Studio 2019 C++ Build Tools, a Windows
SDK, and the `src/lib` submodule populated:

Input and launcher also require a compatible local Steam API dependency;
see the setup command in the input/launcher checkpoint below.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File src/devtools/build_portal2_win64.ps1
```

The helper generates Windows x64 projects, disables automatic Perforce
checkout, and builds Release targets in dependency order. Logs are in `src/build/win64/`. Runtime DLLs are published to
`game/bin/x64/`; static/import libraries go to `src/lib/public/x64/`.
These generated outputs are not source changes to commit.

For an individual target from PowerShell:

```powershell
& ./src/devtools/build_portal2_win64.ps1 -Targets mathlib
```

## Verified checkpoint

- `tier0.dll`: linked successfully; PE machine is `0x8664` (AMD64).
- `interfaces.lib`, `tier1.lib`, `mathlib.lib`: built using MSVC v142,
  Release x64, Windows SDK 10.0.26100.0.
- A native x64 smoke executable passed signed SIMD conversion checks
  (truncation, NaN, infinity, overflow) and SSE2 CPU detection.
- `vstdlib.dll` linked as AMD64 (PE machine `0x8664`) and passed the
  load and allocator smoke test below.

The Windows x64 paths use CPUID intrinsics instead of x86 inline assembly,
SSE2 instead of MMX for four-lane float-to-int conversion, and the existing
portable vector math implementations. Windows x64 `FastSinCos`/`FastCos`
use the CRT trigonometric functions; performance has not been measured.

## vstdlib allocator smoke test

After the Release build, run this from the repository root in an x64 Native
Tools Command Prompt for VS 2019.

```bat
src\devtools\test_vstdlib_win64.cmd
```

The test loads the selected configuration's `vstdlib.dll` and checks its `CreateInterface`
export. The executable links the same `memoverride.obj` as the DLL and
exchanges allocations with `tier0.dll` in both directions. It checks size
queries, zeroing, overflow rejection, reallocations, 64-byte alignment,
and C++ new/delete. It does not call private DLL functions.

For x64 Release with the static UCRT, the CRT allocation wrappers use
tier0-backed base functions. The UCRT retains its aligned and recalloc
implementations. Their size queries use tier0, and an in-place growth
request beyond current capacity fails so aligned realloc can copy safely.
The legacy CRT debug hooks are excluded on modern MSVC x64.

The build also uses pointer-sized process affinity masks and a non-inlined
return-address intrinsic to capture the caller's stack pointer. Coroutine
switching, thread scheduling, other engine targets, external
x64 dependencies, game startup, and gameplay remain unverified.

## Debug x64 checkpoint

The original five core targets compile and link with `-Configuration Debug`.
Debug compatibility changes include the standard `<typeinfo>` header,
Windows stack capture using unwind metadata rather than x86 EBP assembly,
the UCRT x64 debug header layout, and size-dependent allocator header padding.

```powershell
& ./src/devtools/build_portal2_win64.ps1 -Targets tier0,interfaces,tier1,mathlib,vstdlib -Configuration Debug -Rebuild
```

The smoke runner accepts `Debug` or `Release` (default). Run it from an x64
Native Tools Command Prompt. It copies the matching configuration's DLLs
beside the test executable to avoid loading stale DLLs from earlier tests.

```bat
src\devtools\test_vstdlib_win64.cmd Debug
```

The Debug smoke test passes, including allocation, stack capture,
parent-stack copying/referencing, DLL loading, and `FreeLibrary(vstdlib)`.
The previous statistics underflow during DLL unload came from borrowed
external-tracking labels: `CMemoryStack` freed an owner string still used as
a key in the allocator's ordered statistics map. `FindOrCreateEntry` now
interns labels in allocator-owned storage. A regression check mutates a
caller's tracking label before deallocation and confirms that statistics
remain valid. Assertions remain enabled.

Use `-Rebuild` when changing configurations because static libraries share
their output directory. The test runner accepts `--build-only` as its second
argument for running the executable under a debugger.

Debug UCRT allocates debug blocks directly with `HeapAlloc` and frees them
through `_free_base`; redirecting only its base functions to tier0 mixes
heaps. Accordingly Debug keeps its C allocator intact, while overridden C++
new/delete use tier0. Debug C allocations must be freed by their owning CRT;
the Debug smoke test checks this separately from C++/tier0 block exchange.
This differs from the Release allocator contract and still needs an engine
cross-module ownership audit before a Debug game can be considered usable.

The complete Release core build and its expanded allocator/stack smoke test
were rerun successfully after these changes.

## Filesystem checkpoint

Release x64 now also builds `tier2`, `vpklib`, `filesystem_stdio`, `tier3`,
and `appframework`; these are included in the default build order.
These additional targets have not yet been validated in Debug.

Windows x64 vertex copying reuses the existing Apple Silicon memcpy path.
`FastSinCos` shares the POSIX wrapper around `SinCos`. Windows SDK pointer
types and the filesystem time configuration have been updated for x64.
Modern UCRT uses public unbuffered I/O instead of the legacy private
`FILE::_bufsiz` workaround.

From an x64 Native Tools Command Prompt, after the Release build:

```bat
src\devtools\test_filesystem_win64.cmd
```

The test checks the corrected `tier0` CPU feature flags, loads the filesystem
DLL, connects and initializes it, writes and reads 1-, 3-, and 32769-byte
files, checks unbuffered EOF and seeking, and shuts down and unloads the DLL.
It uses and removes a uniquely named file in the Windows temporary directory.
VPK/archive mounting, async I/O, and game startup remain unverified.

## Input and launcher checkpoint

`inputsystem.dll`, `launcher.dll`, and `game/portal2_win64.exe` now build in
Release x64. Appframework includes the existing Windows application/window
sources. The bootstrap loads `bin/x64/launcher.dll` rather than the x86 DLL.

Prepare an import library from an existing, licensed local AMD64 Steam DLL:

```powershell
& ./src/devtools/setup_steam_api_win64.ps1 -SteamApi 'C:\path\to\steam_api64.dll'
```

This inspects the PE architecture and required legacy exports, generates
`src/lib/public/x64/steam_api.lib`, and copies the DLL to `game/bin/x64/`.
It does not download the DLL. The tested local source was SteamVR's media
player installation, `steamvr_media_player_Data/Plugins/steam_api64.dll`.
Other DLL versions may not provide the legacy API. Export matching alone
does not validate Steam interface or controller compatibility.

After the default Release build, run in an x64 Native Tools Command Prompt:

```bat
src\devtools\test_inputsystem_win64.cmd
src\devtools\test_launcher_win64.cmd
```

The first test loads the real input and launcher DLLs, checks `LauncherMain`,
initializes/shuts down input without attaching to a window, and checks button
name conversion. The second runs the actual bootstrap in an isolated test
directory against a test-only launcher entry point, verifying the x64 DLL
path and argument forwarding. It does not start the engine or game. Keyboard
and mouse events, controller hardware, Steam integration, full launcher
startup, and Debug builds of these new targets remain unverified.

## Material and model-rendering libraries

The seven bitmap/texture/cache/material/studio targets are now part of the
default Release build. Skinning and queued mesh copies reuse the portable
macOS paths rather than creating new x64 implementations. A Windows SDK
macro collision with the cache's `UnlockResource` method is handled locally.

After the build, run in an x64 Native Tools Command Prompt:

```bat
src\devtools\test_materials_win64.cmd
```

This verifies RGBA/BGRA conversion, an uncompressed VTF serialize/unserialize
round trip, and factory lookup and unloading of the datacache, material,
and studio-render DLLs. It does not initialize GPU rendering or load a model.

**Texture compression limitation:** the legacy NV/ATI encoder libraries in
this checkout are 32-bit Windows binaries. The Windows x64 build uses the
same unsupported-encoding fallback as macOS for DXT/ATI texture compression;
those conversion requests assert in Debug and return false. This does not
provide a replacement compressor and must not be interpreted as validated
support for every texture operation. Uncompressed RGBA conversion/VTF storage
is tested. The current tests do not establish that the game renders.

## DirectX backend and shader DLL checkpoint

The DirectX 9 backend and both standard shader DLLs build as AMD64 Release,
with source-built `bzip2` and `videocfg` dependencies. They use the existing
AMD64 imports from `src/lib/common/x64/dx11sdk/` and shader include files in
`fxctmp9`/`vshtmp9`, shared with the existing desktop builds. The two shader
projects have separate x64 intermediate/output directories.

The unused ATL time-header include in WMI detection was removed. Actual
DirectX runtime dependencies include the AMD64 `d3dx9_41.dll`, which was
already installed on the test machine; a clean Windows installation may
need the corresponding legacy DirectX runtime.

After the default Release build, run in an x64 Native Tools Command Prompt:

```bat
src\devtools\test_shaderapi_win64.cmd
```

The test loads and unloads the real backend and shader DLLs, queries the
shader-device-manager factory, and checks all registered shader pointers.
It found 6 debug shaders and 120 standard DX9 shaders. It does not create
a GPU device, initialize the material/shader system, compile or activate
shader bytecode, or render anything. Those runtime integration checks,
along with Debug builds of these targets, remain outstanding.

## First GPU integration test

Run after the Release build from an x64 Native Tools Command Prompt:

```bat
src\devtools\test_gpu_win64.cmd
```

The test uses the real CVar, filesystem, material system, DX9 backend, and
standard shader DLLs. It connects their interface factories, initializes
the material system with shader verification enabled, creates a hidden
320x240 window/device, clears its buffer, reads back one RGBA pixel, and
shuts down. The tested readback was exactly `23, 67, 113, 255`.

This exposed and fixed three integration problems: the verification
protocol copied/checked only four bytes of pointers (both endpoints now
use the actual pointer width); the DX9 shader project's verification
sources were not enabled for Win64; and a pre-tessellated index-buffer
builder used an unsigned `0 - 1` index instead of the previous element.
The test's CVar/factory/configuration lifecycle is explicit, including the
fullscreen scratch target required for pixel readback.

The test runs from `src/build/win64` and does not mount or modify an installed
game. It currently reports missing shader bytecode and some missing morph
shader definitions. A successful clear/readback does not establish that
shader programs, materials, meshes, models, or game scenes render correctly.
Connecting the shader assets and exercising actual drawing are next steps.
Debug GPU integration remains untested.

## VGUI and localization checkpoint

`localize.dll`, `vgui_controls.lib`, `vgui_surfacelib.lib`, `vgui2.dll`
(`vgui_dll`), `vguimatsurface.dll`, and `matsys_controls.lib` now build in
Release x64 and are part of the default build order.

Three cross-cutting Windows x64 fixes were needed during build and integration:

- `tslist.h` previously enabled Windows `USE_NATIVE_SLIST` on Win64 and pulled
  `<windows.h>` into core headers, causing widespread Win32 macro collisions
  (`SendMessage`, `PostMessage`, `GetClassName`) in `vgui_controls`. Win64
  `CTSListBase` now uses inline 128-bit `_InterlockedCompareExchange128`
  without including `<windows.h>`.
- `memoverride.cpp` on modern UCRT x64 did not override `_heapmin()` (or
  `_heapchk()`), so `VGui_InitInterfacesList()` failed its `_heapmin() == 1`
  allocator check when `vguimatsurface.dll` connected. Both overrides are now
  present.
- `vgui2`'s `Surface.cpp` was updated from 32-bit `GWL_USERDATA`/`_asm int 3`
  to `GWLP_USERDATA`/`DebuggerBreak()`, and `vguimatsurface` links `rpcrt4.lib`
  on Win64 and logs/returns `NULL` from `CreateHTMLWindow()` because no x64 CEF
  runtime is linked.

Run after the Release build from an x64 Native Tools Command Prompt:

```bat
src\devtools\test_vgui_win64.cmd
```

The test runs `tier0`'s multi-threaded `RunTSListTests` and `RunTSQueueTests`,
connects and initializes `localize.dll`, `vgui2.dll`, and `vguimatsurface.dll`
alongside `vstdlib`, `filesystem_stdio`, `inputsystem`, `materialsystem`, and
`shaderapidx9`, verifies UTF-16 localization lookup and formatting, checks
64-bit `VPANEL`/`HPanel` handle round-trips and panel geometry, creates a
Win32 GDI `Arial` 16px font (`tall=16`, `width('A')=9`), confirms the missing
HTML fallback returns `NULL`, and shuts down cleanly.

Actual VGUI rendering, scheme/resource loading, keyboard/mouse UI event
dispatch, embedded browser support, and Debug builds of these targets remain
unverified.

## Audio, scripting, and scene cache checkpoint

`soundemittersystem.dll`, `vaudio_minimp3.dll`, `vaudio_speex.dll`,
`vscript.dll`, and `scenefilecache.dll` now build in Release x64 and are part
of the default build order.

Instead of the 32-bit `vaudio_miles` / `libspeex.lib` binaries, Windows x64
builds the portable `vaudio_minimp3` MP3 stream decoder and compiles the
bundled Speex 1.0.1 sources directly into `vaudio_speex.dll`. `vscript`
generates `init_nut.h` on Win64 via `src/devtools/bin/texttoarray.ps1` (no
Perl required), undefines Windows' `Yield` macro in `sqclosure.h`, and fixes
the 64-bit `SQRELEASEHOOK` signature (`SQInteger`) in
`SquirrelBindingsUtilsWin32`. `mp3codecs.cpp` guards `std::min` against the
Windows `min` macro.

Run after the Release build from an x64 Native Tools Command Prompt:

```bat
src\devtools\test_audio_vscript_win64.cmd
```

The test mounts a temporary isolated game directory with a minimal
`game_sounds_manifest.txt` and soundscript, verifies `soundemittersystem`
manifest parsing and lookup, exercises `scenefilecache` lifecycle, decodes and
seeks an in-memory 44.1 kHz MP3 frame with `vaudio_minimp3` (`2304` PCM
bytes), runs a Speex encode/decode round trip (`152` compressed bytes ->
`480` samples), and compiles/calls functions in both the Squirrel (`42`) and
Lua (`334`) VMs via `vscript.dll`.

Engine audio playback/mixing, VCD scene playback, game-side VScript bindings,
`valve_avi`/Bink video playback, and Debug builds of these targets remain
unverified.

## Physics checkpoint

`hk_base.lib`, `hk_math.lib`, `ivp_compactbuilder.lib`, `ivp_physics.lib`,
`havana_constraints.lib`, and `vphysics.dll` now build in Release x64 and are
part of the default build order.

All five static physics libraries required `$Macro OUTLIBDIR "$SRCDIR\lib\common" [$WIN64]`
so VPC writes them to `src/lib/common/x64/` instead of `src/lib/common/x64/x64/`
(the same `$LIBCOMMON` pattern used by `bzip2`), and `hk_math.vpc` adds
`ivp_utility` to its Win64 include directories.

Run after the Release build from an x64 Native Tools Command Prompt:

```bat
src\devtools\test_vphysics_win64.cmd
```

The test parses a minimal `default` surface property definition, builds box
collision solids via `IPhysicsCollision::BBoxToCollide`, verifies exact cube
volume (`32768.0`), `CollideWrite`/`UnserializeCollide` round-trip, and
`TraceBox` (`fraction=0.410`, normal `z > 0.99`), then runs 120 simulation
steps (`1/60 s`) in `IPhysicsEnvironment` with gravity `-600`: a falling cube
lands and settles on a static floor (`finalZ=16.43`, `velZ=-0.00`), while a
second cube constrained by a Havana ball-socket pendulum maintains its anchor
distance (`40.01`).

Concave/BSP map collision meshes, vehicles, ragdolls, fluid controllers,
save/restore serialization, and Debug builds of these targets remain
unverified.

## Engine checkpoint

`jpeglib.lib`, `valve_avi.dll`, and `engine.dll` (6,066,688 bytes, PE AMD64
`0x8664`) now build in Release x64 and are part of the default build order.

Key changes for Windows x64:

- `engine_inc.vpc` enables Win64 Windows audio sources (`snd_dev_direct`,
  `snd_dev_wave`, `voice_record_dsound`, `windows_audio`, MP3/voice helpers),
  links the existing AMD64 `dsound.lib`/`dxguid.lib` from
  `src/lib/common/x64/dx11sdk/`, links source-built `jpeglib.lib` and
  `videocfg.lib`, and enables `PORTAL2_WORKSHOP` (leaving `PORTAL2_PUZZLEMAKER`
  disabled on Win64, matching OSX64).
- `snd_dma.cpp` loads `vaudio_minimp3` on Win64 instead of 32-bit
  `vaudio_miles`/`mss32.dll`.
- `sv_uploadgamestats.cpp` updates `CallbackThreadProc`'s return type from
  `unsigned` to `uintp` for `CreateSimpleThread`, and `sys_dll2.cpp` skips the
  x86-only `_asm { fninit }` block on `_WIN64`.
- `source_video_base.vpc` enables the `BINK_VIDEO;AVI_VIDEO;WMV_VIDEO`
  interface definitions on Win64, and `valve_avi.dll` builds `avi.cpp` (with
  `vfw32.lib`) plus `src/avi/bink_stub.cpp`, which provides the required `IBik`
  interface as an explicit unsupported-playback fallback (logs once and returns
  `BIKMATERIAL_INVALID` until a 64-bit Bink/FFmpeg decoder is added).

Run after the Release build from an x64 Native Tools Command Prompt:

```bat
src\devtools\test_engine_win64.cmd
```

The test loads `engine.dll` together with all 13 prerequisite x64 DLLs
(`vstdlib`, `filesystem_stdio`, `inputsystem`, `datacache`, `materialsystem`,
`shaderapidx9`, `studiorender`, `localize`, `vgui2`, `vguimatsurface`,
`soundemittersystem`, `vphysics`, `valve_avi`), verifies `IEngineAPI`,
`IVEngineClient`, `IVEngineServer`, `IGameEventManager2`, `IGameUIFuncs`,
`IEngineSound`, and `IUniformRandomStream` resolution, runs
`IEngineAPI::Connect()` and `Disconnect()`, checks `IBik`'s fallback return,
and shuts down cleanly.

Full `IEngineAPI::Init()`/`Run()` startup against mounted Portal 2 game data,
audio playback, video playback, networking, matchmaking, `client.dll`/`server.dll`,
and Debug builds remain unverified.

## Game support libraries checkpoint

`blobulator.lib`, `particles.lib`, `bonesetup.lib`, `choreoobjects.lib`,
`raytrace.lib`, `meshutils.lib`, and `responserules_runtime.lib` now build in
Release x64 and are part of the default build order.

`blobulator`'s `fasttrunc.h` now uses the existing portable C++ rounding and
truncation helpers on `_WIN64` instead of x86 inline assembly, and
`blobulator.vpc` sets `$Macro OUTLIBDIR "$SRCDIR\lib\common" [$WIN64]` and
enables the `tier0\platform.h` force-include on Win64.

Run after the Release build from an x64 Native Tools Command Prompt:

```bat
src\devtools\test_gamelibs_win64.cmd
```

The test verifies `blobulator`'s Win64 rounding/truncation helpers, runs a
SIMD 4-ray `RayTracingEnvironment::Trace4Rays` intersection test (`hitDist=10.00`,
2 hits / 2 misses), computes a 3D convex hull of a unit cube plus interior
point via `meshutils::ConvexHull3D` (`8` vertices, `36` indices), exercises
`CChoreoScene`/`CChoreoActor` lookup, and tests `ResponseRules::CriteriaSet`
storage and lookup.

Full particle simulation/rendering, skeletal bone setup/IK, `libpng`/`zlib`
for economy UI thumbnails, protobuf/`gcsdk`/`matchmaking`, `client.dll`,
`server.dll`, and Debug builds of these libraries remain unverified.

## Protobuf, GCSDK, and matchmaking checkpoint

`libprotobuf.lib`, `gcsdk.lib`, `matchmakingbase.lib`, and
`game/portal2/bin/x64/matchmaking.dll` (684,032 bytes, PE AMD64 `0x8664`) now
build in Release x64 and are part of the default build order.

Key changes for Windows x64:

- `src/thirdparty/protobuf-2.3.0/libprotobuf.vpc` builds the bundled Protobuf
  2.3.0 sources as a native `/MT` x64 static library (`lib/public/x64/libprotobuf.lib`);
  `vsprojects/config.h` disables the deprecated `<hash_map>`/`<hash_set>`
  headers on `_MSC_VER >= 1900` so Protobuf uses its standard `std::map`/`std::set`
  fallback cleanly.
- `gcsdk_game.vpc` compiles generated `steammessages.pb.cc` on Win64 without
  PCH (matching `gcsdk_gcmessages.pb.cc`), replaces legacy `typeinfo.h` with
  standard `<typeinfo>` in `job.cpp` and `gcclient_sharedobjectcache.cpp`
  (moving the include outside `namespace GCSDK`), and uses `_get_timezone()` /
  `_get_daylight()` on modern UCRT in `rtime.cpp`.
- `matchmaking_base.vpc`, `matchmaking_portal2.vpc`, and `matchmaking_inc.vpc`
  add dedicated x64 intermediate/output directories, Win64 socket libraries,
  `steam_api`, and `libprotobuf`.

Run after the Release build from an x64 Native Tools Command Prompt:

```bat
src\devtools\test_matchmaking_win64.cmd
```

The test verifies a Protobuf 2.3.0 wire serialize/parse round-trip of
`CMsgProtoBufHeader` (`14` bytes, `source_app_id=620`), loads and initializes
`matchmaking.dll` with `vstdlib` and `filesystem_stdio`, verifies
`IMatchTitle::GetTotalNumPlayersSupported() == 2`, checks `mm_tu_string == "20110805"`,
confirms all matchmaking sub-interfaces resolve, and shuts down cleanly.

Live Steam lobby/networking sessions, GC messaging, `server.dll`, `client.dll`,
and Debug builds of these targets remain unverified.

## Server DLL checkpoint

`game/portal2/bin/x64/server.dll` (11,370,496 bytes, PE AMD64 `0x8664`) now
builds in Release x64 and is part of the default build order.

Key changes for Windows x64:

- `src/public/vscript/ivscript.h`: `DEFINE_SCRIPTDESC_FUNCTION` now emits the
  explicit `template <>` specialization on MSVC 2019+ (`_MSC_VER >= 1900`),
  matching `_IMPLEMENT_ENT_SCRIPTDESC_ACCESSOR` and resolving all
  `GetScriptDesc<T>` link symbols across entity classes.
- `src/game/server/h_export.cpp`: `DllMain` previously checked
  `sizeof(inputfunc_t) != sizeof(int)` and returned `FALSE` on 64-bit Windows
  (`ERROR_DLL_INIT_FAILED` / 1114); it now checks `sizeof(intp)` (`8` bytes
  with `SINGLE_INHERITANCE`).
- `src/game/server/physics_main.cpp`: replaced legacy `typeinfo.h` with
  standard `<typeinfo>`.
- `server_base.vpc`, `server_econ_base.vpc`, and `server_portal2.vpc`: added
  dedicated x64 output/intermediate directories, `texttoarray.ps1` for `.nut`
  script headers on Win64, `rpcrt4.lib`/`ws2_32.lib`, `steam_api`, `blobulator`,
  economy sources, and Protobuf files (without 32-bit CEG).

Run after the Release build from an x64 Native Tools Command Prompt:

```bat
src\devtools\test_server_win64.cmd
```

The test loads `server.dll`, verifies `IServerGameDLL`, `IServerGameEnts`,
`IServerGameClients`, and `IServerDLLSharedAppSystems` (`2` shared systems),
checks `GetTickInterval()` (`0.016667`), walks all `236` registered
`ServerClass` SendTables (confirming `CPortal_Player`, `CProp_Portal`, and
`CWeaponPortalgun`), and unloads cleanly.

`IServerGameDLL::DLLInit()` against `engine.dll`, map loading, entity
simulation, save/restore, and Debug builds remain unverified.

## Client DLL checkpoint

`game/portal2/bin/x64/client.dll` (11,905,536 bytes, PE AMD64 `0x8664`) now
builds in Release x64 and is part of the default build order (58 targets total).

Key changes for Windows x64:

- `src/vpc_scripts/projects.vgc`, `src/game/client/client_base.vpc`, and
  `src/game/client/client_portal2.vpc`: enabled `$WIN64` for `client`, added
  dedicated x64 output/intermediate directories, `texttoarray.ps1` for `.nut`
  script headers on Win64, `tier0\platform.h` force-include, `PORTAL2_WORKSHOP`
  (keeping `PORTAL2_PUZZLEMAKER` disabled on Win64 like OSX64), `winmm.lib`,
  `rpcrt4.lib`, `ws2_32.lib`, `Imm32.lib`, `jpeglib`, `vpklib`, and Economy /
  Win32 / MP3 / Protobuf source folders while keeping 32-bit `npsclient.lib`
  and `ENABLE_HTMLWINDOW` restricted to `$WIN32`.
- `src/game/client/particlemgr.h`, `src/game/client/c_baseentity.cpp`,
  `src/game/client/physics_main_client.cpp`,
  `src/game/shared/predictioncopy.cpp`,
  `src/game/shared/predictioncopy_helpers.cpp`, and
  `src/game/shared/predictioncopy_test.cpp`: replaced removed legacy
  `typeinfo.h` includes with standard `<typeinfo>`.
- `src/game/client/portal2/gameui/portal2/uigamedata_storage.cpp`: updated
  `UIGameDataJobWrapperFn` return type from `unsigned` to `uintp` to match
  `CreateSimpleThread` on 64-bit platforms.
- `src/game/client/in_trackir.cpp`: guarded 32-bit TrackIR (`npsclient.lib`)
  calls out on `_WIN64`.
- `src/common/imageutils.cpp`: guarded `libpng` read/write paths out on
  `_WIN64` (matching `_X360`, returning `CE_SOURCE_FILE_FORMAT_NOT_SUPPORTED`)
  because no x64 `zlib` sources are present in the repository.

Run after the Release build from an x64 Native Tools Command Prompt:

```bat
src\devtools\test_client_win64.cmd
```

The test loads `client.dll`, verifies `IBaseClientDLL`, `IClientEntityList`,
`IClientDLLSharedAppSystems` (`2` shared app systems), and `GameUI011`, walks
all `270` registered `ClientClass` RecvTables (confirming `CPortal_Player`,
`CProp_Portal`, and `CWeaponPortalgun`), and unloads cleanly.

End-to-end game launch via `portal2_win64.exe` against mounted Portal 2 assets
and VPKs is documented in the runtime launch checkpoint below. PuzzleMaker,
TrackIR, Bink/FFmpeg video, PNG/DXT encoding, and Debug builds remain unverified.

## Isolated runtime launch checkpoint

`portal2_win64.exe` now launches cleanly against an isolated copy of a local
Steam Portal 2 installation staged under `src/build/win64/portal2_runtime`
(gitignored; the Steam installation is read-only and unmodified), loads all
native x64 DLLs strictly from `bin\x64\` and `portal2\bin\x64\`, initializes
DirectSound audio, renders the `PORTAL 2` window, and loads real campaign maps
(`sp_a1_intro1` and `sp_a1_intro4`) with VScript (`mapspawn.nut`), lightmaps,
and zero `S_StartSound` failures.

Key runtime fixes for Windows x64:

- `src/public/filesystem_init.cpp`, `src/tier1/interface.cpp`, and
  `src/engine/sv_main.cpp`: updated `AddGameBinDir`,
  `FileSystem_GetExecutableDir`, `FileSystem_GetBaseDir`, `Sys_LoadModule`, and
  client DLL CRC lookup on `_WIN64` to resolve `bin\x64` and `portal2\bin\x64`
  instead of 32-bit `bin` / `portal2\bin`.
- `src/engine/modelloader.cpp`: fixed an LLP64 pointer truncation bug in
  `Hunk_AllocNameAlignedClear_`, which cast `pMem` to 32-bit `unsigned long`
  while aligning surface allocations (`Mod_LoadFaces` crash on map load); it
  now uses `uintp`.
- `src/public/tier1/utlsymbol.h`: zero-padded `FileNameHandleInternal_t` to 8
  bytes on `PLATFORM_64BITS` (`unsigned int pad = 0`) so
  `CUtlFilenameSymbolTable::FindOrAddFileName` / `FindFileName` no longer read
  4 uninitialized stack bytes into the upper half of `FileNameHandle_t` (which
  broke `_master.cache` and `modelsounds.cache` lookups).
- `src/avi/bink_stub.cpp`: `SetDirectSoundDevice` and `SetMilesSoundDevice` now
  return `true` so `CAudioDirectSound::Init()` succeeds instead of falling back
  to WaveOut when Bink playback is unavailable.
- `src/inputsystem/inputsystem.cpp`: replaced the hardcoded 32-bit `BYTE lpb[40]`
  `WM_INPUT` buffer with a properly sized `RAWINPUT` struct (`48` bytes on Win64)
  and checked `GetRawInputData` for failure; on x64 the 40-byte buffer caused
  `GetRawInputData` to fail with `ERROR_INSUFFICIENT_BUFFER` and read
  `raw->data.mouse.lLastY` out of bounds at offset 40, locking the camera upward
  under `m_rawinput 1`.
- `src/vpc_scripts/source_{dll,lib,exe_win}_win32_{debug,release}.vpc` and
  `src/game/shared/portal/portalsimulation.cpp`: switched Windows x64 from
  `/fp:fast` to `/fp:precise` and added an explicit `m_bLocalDataIsReady` guard
  in `CPortalSimulator::MoveTo`. Under MSVC v142 x64 `/fp:fast`, `ucomiss` omits
  parity (`jp`) checks for unordered NaN operands, causing `NaN == x` to
  evaluate `true` and `NaN != x` to evaluate `false`. Any portal whose
  `PS_PlacementData_t` started with `ptCenter.Invalidate()` (`NaN`) and
  `qAngles == (0, 0, 0)` (such as `portal_orange_mtg` on `sp_a1_intro3` or any
  `+X`-facing portal) early-returned from `MoveTo()` without carving the portal
  wall or setting `m_bLocalDataIsReady`, blocking traversal through both portals
  in the linked pair (and similarly affecting `Invalidate()` sentinel checks in
  `prop_mirror`/`c_prop_mirror` and other systems). Verified live bidirectional
  portal traversal on `sp_a1_intro3` (including `portal_orange_mtg` at
  `angles = (0, 0, 0)` and a freshly fired blue portal).
- `src/devtools/stage_portal2_win64.ps1`: stages an isolated Portal 2 test copy
  from a local Steam install into `src/build/win64/portal2_runtime` (excluding
  32-bit DLLs and personal `SAVE` data) and overlays the freshly built Win64
  binaries (`-BinariesOnly` updates binaries in place after incremental builds).

Stage and launch from PowerShell:

```powershell
& ./src/devtools/stage_portal2_win64.ps1
& ./src/build/win64/portal2_runtime/portal2_win64.exe -game portal2 -windowed -w 1280 -h 720 -novid -condebug -console
```

Full playthroughs, co-op/multiplayer networking, portal rendering edge cases,
save/load cycles, PuzzleMaker, TrackIR, Bink/FFmpeg video playback, PNG/DXT
encoding, and Debug builds of the full game remain unverified.
