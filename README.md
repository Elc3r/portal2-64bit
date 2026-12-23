# Portal 2 64-bit

Valve's Mac version of Portal 2 stopped working when macOS Catalina dropped
support for 32-bit apps. This port builds the game and engine for Intel (`x86_64`)
and Apple Silicon (`arm64`). The build and installer default to your Mac's
native architecture. The Apple Silicon build is experimental.

This project is based on the leaked Portal 2 source code and parts of
other Source engine branches. **Not for commercial use.**

You can keep your existing Steam installation, DLC and saves. The port
uses the original 32-bit VScript save format and supports controllers
through Apple's Game Controller framework.

The full single-player campaign is playable from start to finish (completed on
Apple Silicon `arm64`). Co-op and broader Steam Workshop testing are still in
progress.

## Why a native port?

Running the official 32-bit Windows build on Apple Silicon via CrossOver
(WineD3D) suffers from heavy stuttering and unusable mouse input.

In a `timedemoquit` benchmark on an Apple M1 Max (32 GB) using the same
1,279-frame demo on `sp_a2_triple_laser` at `1920×1080` windowed with
matching settings and VSync disabled (average of 3 runs after warmup):

| Build | Average FPS | Frame time | Backend |
| --- | ---: | ---: | --- |
| Native macOS (`arm64` Release) | **237.5 FPS** | 4.21 ms | ToGL / OpenGL |
| Windows 32-bit (CrossOver) | **49.7 FPS** | 20.13 ms | WineD3D |

The native `arm64` build is **4.8× faster** (`−79%` frame time) with
smooth frame pacing and working mouse controls.

## Build and install

I don't publish precompiled builds. To build the port, you'll need macOS 12
or later, Xcode, Git, Python 3.12 or later and Portal 2 installed through Steam.

The original Mac game ships with a 32-bit `libsteam_api.dylib`. You'll need
a copy that supports your target architecture and the legacy Steamworks API.
You may find one in an older Steamworks SDK or another 64-bit Mac game you
have installed.
The build script lists any missing symbols.

A plain `git clone` is enough on macOS. You can skip Git LFS and the
[`src/lib` submodule](BUILD_MACOS.md#optional-prebuilt-libraries).
Choose a path without spaces and replace the example `--steam-api` path
with the path to your library.

```sh
git clone https://github.com/Elc3r/portal2-64bit.git
cd portal2-64bit/src
python3 devtools/build_portal2_macos.py --steam-api "/path/to/libsteam_api.dylib"
```

To use the Intel build under Rosetta 2 on Apple Silicon, add `--arch x86_64`
to both the build and install commands, including the dry run. See the
[Apple Silicon instructions](BUILD_MACOS.md#apple-silicon).

Preview the changes first. The installer backs up the original
`portal2_osx` and `portal2.sh` as `.old` files. If you use a different
Steam library, add `--game-dir "/path/to/steamapps/common/Portal 2"` to
both commands below.

```sh
python3 devtools/install_portal2_macos.py --dry-run
```

If the preview looks right, run the installer. Close the game first if
you're updating an existing build.

```sh
python3 devtools/install_portal2_macos.py
```

Launch Portal 2 from Steam as usual. The launcher passes `-insecure` to
disable VAC.

The [macOS build guide](BUILD_MACOS.md) covers custom Steam libraries,
running from the checkout, building in Xcode and restoring the original game.

## Credits and contact

Thanks to [nillerusr](https://github.com/nillerusr) for the engine and
physics code that filled gaps in the original source.
The [physics notes](src/vphysics/RECONSTRUCTION.md)
explain what was reconstructed from the original Mac binary.

See [CREDITS.md](CREDITS.md) for the remaining sources and licenses,
including [Valve's SDK license](LICENSE) and the [FFmpeg notice](src/thirdparty/ffmpeg/README.md).

This is an unofficial project with no affiliation with Valve.
If you own rights to material in this repository, contact me at
[elc3r.dev@icloud.com](mailto:elc3r.dev@icloud.com). I'll review your concerns
promptly and remove the material if necessary.
