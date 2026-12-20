# Sources and licenses

## Where the code came from

The leaked Portal 2 source tree was incomplete. This port fills in the missing
parts with code from other Source engine projects and leaks, plus work based
on the original Mac game.

- This port uses engine code from
  [nillerusr/source-engine](https://github.com/nillerusr/source-engine) and
  [Elc3r/source-engine](https://github.com/Elc3r/source-engine).
  See the [FFmpeg implementation references](src/devtools/valve_avi_ffmpeg_reference.json)
  for the video code.
- [`unitlib.cpp`](https://github.com/nillerusr/source-engine/blob/ed8209cc35c61fbd8ddff8480962a01c981eef2f/unitlib/unitlib.cpp)
  and [`sse2neon.h`](https://github.com/nillerusr/source-engine/blob/ed8209cc35c61fbd8ddff8480962a01c981eef2f/common/sse2neon.h)
  match `nillerusr/source-engine` at `ed8209cc` byte for byte. Portal 2 already
  included `unitlib.h`. See the [VPC notes](src/external/vpc/README.md#bootstrap-implementation-and-provenance).
- The physics code builds on `ivp` from
  [nillerusr/source-physics](https://github.com/nillerusr/source-physics).
  Parts of Portal 2's physics were reconstructed by examining the original
  32-bit Mac library (`bin/osx32/vphysics.dylib`) in Ghidra and comparing the
  decompiled code with the assembly. The [import record](src/devtools/vphysics_import.json)
  and [reconstruction notes](src/vphysics/RECONSTRUCTION.md) describe which
  parts came from each source.
- [minimp3](src/thirdparty/minimp3/README.md) comes from
  [nillerusr/source-thirdparty](https://github.com/nillerusr/source-thirdparty).
- The `cstrike15_src` leak supplied missing code for `src/localize`,
  [the response system](src/responserules/runtime/UPSTREAM.md) and
  [libpng 1.5.2](src/thirdparty/libpng-1.5.2/README.portal2.md).

## Valve

Valve Corporation owns the original Portal 2 and Source engine code, assets
and trademarks. This repository includes legacy console artwork in
`src/common/xlast_portal2/`. The game archives (`*.vpk`) come from Steam.

The [Source 1 SDK license](LICENSE) and
[Valve's third-party notices](ThirdPartyLegalNotices.txt) are included for
reference. The SDK license alone does not grant permission to redistribute
proprietary or leaked material. This port does not relicense that material.

## Third-party software

Third-party components retain their own copyrights and licenses.

- [SDL2](src/thirdparty/SDL2/SDL_copying.h) (notice in header)
- [libpng 1.5.2](src/thirdparty/libpng-1.5.2/LICENSE)
- [minimp3](src/thirdparty/minimp3/LICENSE)
- [protobuf 2.3.0](src/thirdparty/protobuf-2.3.0/COPYING.txt) and bundled
  [Google Test](src/thirdparty/protobuf-2.3.0/gtest/COPYING)
- [Speex](src/engine/voice_codecs/speex/source/COPYING)
- [Lua 5.1.4](src/vscript/languages/lua/lua-5.1.4/COPYRIGHT)
- [Squirrel](src/vscript/languages/squirrel/COPYRIGHT)
- [GameMonkey Script](src/vscript/languages/gm/doc/GameMonkeyLicense.pdf)
- LZMA SDK ([LGPL](src/utils/lzma/LGPL.txt), [CPL](src/utils/lzma/CPL.html))
- [PuTTY](src/devtools/bin/putty/LICENCE)
- [sse2neon](src/external/vpc/common/sse2neon.h) (MIT license in header)

Additional bundled components retain notices in their source headers or
[ThirdPartyLegalNotices.txt](ThirdPartyLegalNotices.txt) (`bzip2`, `jpeglib`,
`XZip`/`XUnzip`, and `ivp`). Legacy upstream items without separate license
files in this tree include `src/vscript/languages/python/python-2.5.1/` and
third-party build utilities under `src/devtools/bin/` (`IKVM`, `antlr`, `mysql.exe`,
`gnu/`, `diff`, `grep`, `sed`).

The macOS build downloads **FFmpeg 6.1.6** and links it statically into
`valve_avi.dylib`. See the [FFmpeg notice](src/thirdparty/ffmpeg/README.md)
for the exact source and build options, and the
[LGPL 2.1 or later](src/thirdparty/ffmpeg/COPYING.LGPLv2.1) for its terms.
