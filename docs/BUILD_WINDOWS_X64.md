# Windows x64 build experiment

This branch does not yet produce a playable Windows build. The current
checkpoint builds `tier0`, `interfaces`, `tier1`, and `mathlib` as AMD64.
`vstdlib` is the next blocker.

## Reproduce

From the repository root, with Visual Studio 2019 C++ Build Tools, a Windows
SDK, and the `src/lib` submodule populated:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File src/devtools/build_portal2_win64.ps1
```

The helper generates Windows x64 projects, disables automatic Perforce
checkout, and builds Release targets in dependency order. It currently stops
at `vstdlib`. Logs are in `src/build/win64/`. Runtime DLLs are published to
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
- No game startup, allocator integration, or gameplay testing has been done.

The Windows x64 paths use CPUID intrinsics instead of x86 inline assembly,
SSE2 instead of MMX for four-lane float-to-int conversion, and the existing
portable vector math implementations. Windows x64 `FastSinCos`/`FastCos`
use the CRT trigonometric functions; performance has not been measured.

## Next blocker: modern CRT memory overrides

`src/public/tier0/memoverride.cpp` replaces both public allocation functions
and private functions from older MSVC runtimes. With v142/UCRT it fails to
compile because `_CRTNOALIAS`/`_CRTRESTRICT` are unavailable, `_calloc_base`
and `_recalloc_base` have different signatures, and `_msize_base` has a
different exception specification. CRT debug macros also collide with its
definitions of `_crtDbgFlag` and `_crtBreakAlloc`.

The next step is a deliberate UCRT-compatible allocator integration, with
allocation/reallocation/alignment and cross-module ownership checks. Simply
disabling memory overrides would not validate allocation compatibility
between engine modules. Other engine targets and external x64 dependencies
remain unverified.
