# FFmpeg 6.1.6 for macOS

The macOS port uses [FFmpeg](https://ffmpeg.org/), copyright the FFmpeg
developers, to decode video and audio. The configuration used here is licensed
under the [GNU Lesser General Public License, version 2.1 or later](COPYING.LGPLv2.1).
That license applies to FFmpeg and does not grant rights to Valve's code or data.

## What the build uses

[setup_ffmpeg_macos.py](../../devtools/setup_ffmpeg_macos.py) downloads the
[upstream source archive](https://ffmpeg.org/releases/ffmpeg-6.1.6.tar.xz),
verifies its SHA-256 digest and builds it without source patches. This directory
contains the notice and license only. The downloaded sources, including
upstream's `LICENSE.md`, remain in `src/build/ffmpeg-intel/ffmpeg-6.1.6/`.
For native Apple Silicon builds, substitute `ffmpeg-arm64` for `ffmpeg-intel`
in these paths.

```text
SHA-256  d4fcb164028dd3beee5d92c0ac72e46aac6973c75ea12dc14de07bf8f407370a
```

The build disables GPL, version 3 and nonfree components with `--disable-gpl`,
`--disable-version3` and `--disable-nonfree`. The generated
`src/build/ffmpeg-intel/obj/config.h` records the resulting license in
`FFMPEG_LICENSE`. The [video module](../../avi/valve_avi.vpc) links
`libavformat`, `libavcodec`, `libavutil`, `libswresample` and `libswscale`
**statically** into `valve_avi.dylib`.

## Distribution

This project publishes source code only. The installation package is built locally
for personal installation. Redistributing a linked build would require a
separate review of [LGPL sections 5 and 6](COPYING.LGPLv2.1), including
notices, corresponding library source and a way for recipients to relink
with a modified FFmpeg. See [FFmpeg's licensing guidance](https://ffmpeg.org/legal.html).
Permissions for Steamworks, the game and other components must be assessed
separately.
