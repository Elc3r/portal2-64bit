This directory contains the libpng 1.5.2 runtime source subset (15 library C
sources, four private headers, upstream README, and LICENSE). Examples,
upstream tests, and original build systems are omitted.

Two private-header adaptations support the macOS SDK:

- `pngstruct.h` includes the SDK's `<zlib.h>` instead of Valve's absent
  relative `zlib-1.2.5` header.
- `pngpriv.h` uses `<math.h>` instead of the classic Mac `<fp.h>` path.

The public `png.h`, `pngconf.h`, and `pnglibconf.h` headers are already present
in `public/libpng` and are used directly by the VPC project.

The `png` VPC project targets macOS x86-64, produces `libpng.a`, and publishes
`lib/public/osx64/png.a` through the usual static-library build step. Consumers
must also link zlib (the macOS SDK provides it via `-lz`).
