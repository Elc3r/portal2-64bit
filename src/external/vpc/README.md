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

`unitlib/unitlib.cpp` has been restored from the local `source-engine` checkout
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

An ARM64 engine target, engine platform fixes, and missing engine dependencies
are separate work. Building an ARM64 VPC executable does not port the engine.
Steam game data is installed separately in `../game`, matching the VPC output
paths; it is not needed to build or run the generator.

## Bootstrap implementation

Compatibility changes in this directory affect VPC's private copies of tier0,
tier1, and vstdlib, not the engine's corresponding libraries. ARM64 profiling
uses monotonic nanoseconds with a matching 1 GHz timer scale. Pointer-based
handles retain their full width on 64-bit hosts.

`common/sse2neon.h` was copied unchanged from the local `source-engine` checkout
(HEAD `158e32ae`), retaining its original license and contributor notices.
It supplies the intrinsics referenced by the shared headers used by VPC.
