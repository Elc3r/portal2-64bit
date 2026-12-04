This is the libpng 1.5.2 runtime source subset from the local
`cstrike15_src/thirdparty/libpng-1.5.2` reference. The 15 library C sources,
four private headers, upstream README and LICENSE were copied from that tree.
Two private-header adaptations support the current macOS SDK: `pngstruct.h`
includes the SDK's `<zlib.h>` instead of Valve's absent relative `zlib-1.2.5`
header, and `pngpriv.h` uses `<math.h>` instead of the classic Mac `<fp.h>` path.
Examples, upstream tests and the original build systems are omitted.

The public `png.h`, `pngconf.h` and `pnglibconf.h` are already present in
`public/libpng`. All three match the reference after newline normalization;
the new VPC project compiles against those existing public headers.

The `png` VPC project targets macOS x86-64, produces `libpng.a`, and publishes
`lib/public/osx64/png.a` through the usual static-library build step. Consumers
must also link zlib (the macOS SDK provides it via `-lz`). See the macOS build
instructions in `external/vpc/README.md` for generation and validation commands.
