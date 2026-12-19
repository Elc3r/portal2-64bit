# Portal 2 — Intel macOS (x86_64)

This repository ports **Portal 2** to 64-bit Intel macOS (`x86_64`). On Apple
Silicon Macs it runs under Rosetta 2.

No game assets are included. You need Steam with an account that owns Portal 2,
along with a local `x86_64` Steamworks library (`libsteam_api.dylib`) using the
legacy API — the original 32-bit `i386` binary cannot be used.

## Highlights

- Single-project VPC build producing `portal2_osx64.xcodeproj` (Debug and Release)
- Packaged Steam overlay (`build/steam/Release/`) that preserves original game
  data, DLCs, saves, settings, and `osx32` binaries
- Safe installer (`devtools/install_portal2_macos.py`) with `lipo` architecture
  checks and non-destructive `.old` backups
- Original 32-bit Portal 2 VScript save format compatibility
- FFmpeg 6.1.6 video decoding (downloaded and verified on first build)
- Native macOS GameController support with hotplug handling and PlayStation glyphs
- `-insecure` enforced on launches to keep VAC disabled

## Requirements

- Git with [Git LFS](https://git-lfs.com/) (used by the `lib/` submodule)
- macOS with Xcode and the macOS SDK
- Python 3.12 or later
- A checkout path without spaces
- Rosetta 2 (on Apple Silicon)
- Steam with Portal 2 installed and owned
- A local `x86_64` legacy `libsteam_api.dylib`

## Quick Start

1. Clone with submodules (ensure `git lfs install` has been run so `lib/`
   downloads properly):

   ```sh
   git clone --recursive <repo-url>
   ```

   Prebuilt libraries in `lib/` are tracked via the
   [`dreadcraftteam/portal2_libs`](https://github.com/dreadcraftteam/portal2_libs)
   submodule (HTTPS, Git LFS).

2. Build and package for Intel macOS:

   ```sh
   python3 devtools/build_portal2_macos.py --steam-api "/path/to/libsteam_api.dylib"
   ```

3. Quit Portal 2, preview the overlay installation, then install into Steam:

   ```sh
   python3 devtools/install_portal2_macos.py --dry-run
   python3 devtools/install_portal2_macos.py
   ```

4. Launch Portal 2 normally from Steam.

For full build options, local development workflows, Xcode usage, custom Steam
library paths, and reverting an installation, see [BUILD_MACOS.md](BUILD_MACOS.md).

## Key Files & Documentation

| Path | Description |
| --- | --- |
| [BUILD_MACOS.md](BUILD_MACOS.md) | Full build, packaging, Steam install, and local dev guide |
| [devtools/build_portal2_macos.py](devtools/build_portal2_macos.py) | End-to-end build, dependency setup, and packaging script |
| [devtools/install_portal2_macos.py](devtools/install_portal2_macos.py) | Steam overlay installer with architecture checks and backups |
| [devtools/launch_portal2_dev.command](devtools/launch_portal2_dev.command) | Local development launcher (windowed mode, console log) |
| [external/vpc/README.md](external/vpc/README.md) | VPC bootstrap on macOS and detailed porting notes |

## Disclaimer

This repository contains Valve's Source Engine / Portal 2 code modified for
64-bit macOS compatibility. It does **not** include copyrighted game assets
(`*.vpk`, maps, textures, audio, or DLCs), and requires a legitimate Steam copy
of Portal 2 to play. All trademarks and original copyrights belong to their
respective owners.
