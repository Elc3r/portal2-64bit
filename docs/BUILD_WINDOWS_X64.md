# Windows x64 build experiment

This branch does not yet produce a playable Windows build. The current
checkpoint builds `tier0`, `interfaces`, `tier1`, `mathlib`, and `vstdlib` as AMD64.

## Reproduce

From the repository root, with Visual Studio 2019 C++ Build Tools, a Windows
SDK, and the `src/lib` submodule populated:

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

The test loads the published `vstdlib.dll` and checks its `CreateInterface`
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
switching, thread scheduling, Debug builds, other engine targets, external
x64 dependencies, game startup, and gameplay remain unverified.
