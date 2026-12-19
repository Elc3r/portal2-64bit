# VPC on macOS

Run the bootstrap wrapper from the repository root:

```sh
./devtools/bin/vpc /help
```

The wrapper builds the standalone VPC executable against the installed Xcode
macOS SDK and forwards all arguments to it. On Apple Silicon it compiles as a
native ARM64 binary and does not require Rosetta. Intermediate objects live
under `external/vpc/utils/vpc/obj`. Set `VPC_JOBS` to control build parallelism.

Generated projects and bootstrap binaries are ignored by Git.

## Xcode generation

The `/osx64` target generates **x86-64** engine projects regardless of the host
architecture. To generate the combined Portal 2 project:

```sh
python3 devtools/build_portal2_macos.py --generate-only
```

This creates `portal2_osx64.xcodeproj` with Debug and Release configurations.
Full build, packaging, and installation instructions are in
[BUILD_MACOS.md](../../BUILD_MACOS.md).

Individual targets can also be generated directly, for example:

```sh
./devtools/bin/vpc /osx64 +tier0 /mksln tier0_osx64 /nop4add
```

Shared Xcode settings live in `devtools/{base,debug,release}.xcconfig`. They
use the installed macOS SDK and Apple Clang directly, and disable automatic
Perforce checkout during Xcode builds. Optional Perforce library lookup
messages during generation do not prevent project creation.

## Bootstrap implementation and provenance

Compatibility changes in `external/vpc/` apply only to VPC's private copies of
`tier0`, `tier1`, and `vstdlib`, not the engine's libraries. ARM64 profiling
uses monotonic nanoseconds with a matching 1 GHz timer scale, and pointer-based
handles retain full 64-bit width.

- `unitlib/unitlib.cpp` was restored from
  [`Elc3r/source-engine`](https://github.com/Elc3r/source-engine) (`158e32ae`),
  using the existing Portal 2 unitlib header so VPC generation passes source
  validation without `/nocheckfiles`.
- `external/vpc/common/sse2neon.h` was copied unchanged from
  [`Elc3r/source-engine`](https://github.com/Elc3r/source-engine) (`158e32ae`),
  retaining its original license and contributor notices. It supplies the SIMD
  intrinsics referenced by the shared headers used by VPC.
