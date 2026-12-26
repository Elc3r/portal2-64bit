# Portal 2 for macOS

Use Xcode with the macOS SDK, Python 3.12 or later and a checkout without spaces
in its path. Start Steam with an account that owns Portal 2. On Apple Silicon
only the Intel game build requires Rosetta.

Start at the repository root and enter the source directory. All paths and
commands below are relative to `src/` unless stated otherwise.

```sh
cd src
```

## Apple Silicon

The build and installer default to `arm64` on Apple Silicon, even when Python
runs under Rosetta. Intel Macs default to `x86_64`. The Steamworks SDK 1.53a
Mac runtime contains both architectures.

```sh
python3 devtools/build_portal2_macos.py --steam-api "/path/to/libsteam_api.dylib"
python3 devtools/install_portal2_macos.py --dry-run
```

To install after checking the preview, repeat the second command without
`--dry-run`. To play from the checkout with local data, use
`python3 devtools/build_portal2_macos.py --run`.

| Target | Xcode project | Derived Data | Steam package |
| --- | --- | --- | --- |
| `arm64` | `portal2_arm64.xcodeproj` | `build/xcode-arm64` | `build/steam-arm64` |
| `x86_64` | `portal2_osx64.xcodeproj` | `build/xcode-intel` | `build/steam` |

Both targets publish to the same development game and `lib/public/osx64`
directories. Build one at a time. When switching, run the build script for
the desired target before launching or using Xcode. Both installers use the
same Steam paths, so installing one architecture replaces the other.

The arm64 Release build is playable from start to finish and has completed a
full single-player campaign playthrough on Apple Silicon. Co-op and broader
Steam Workshop coverage are still being tested.

## Build

To override the native target, pass `--arch x86_64` or `--arch arm64` to
both the build and installer, including the dry run. Place the option before
`--run` and any game arguments.

The headers in `public/steam` target Steamworks SDK **1.53a**. Use
`redistributable_bin/osx/libsteam_api.dylib` from that SDK. Pass the library
again when upgrading a checkout that previously used SDK 1.52. Setup and
packaging check the selected slice for the engine's imports and the
`SteamInput006` and `SteamUGC016` flat API exports. The original game's
i386 library cannot be used.

```sh
python3 devtools/build_portal2_macos.py --steam-api "/path/to/libsteam_api.dylib"
```

Later builds can use the copy in `../game/bin/libsteam_api.dylib` by default.
The script prepares Protobuf and VPC, downloads and verifies FFmpeg 6.1.6 on
first use and builds the All scheme of the selected project.
The video module links FFmpeg statically. See the
[FFmpeg notice](src/thirdparty/ffmpeg/README.md) for the source archive,
build options and license.

Steamworks 1.53a keeps the existing game connection handshake and controller
action sets. Its public API no longer provides the legacy CSER server address
for benchmark and game statistics uploads. Benchmarks still save locally.
This limitation is separate from Steam achievements and player stats.

VPC publishes the executable to `../game`, engine libraries to `../game/bin`
and game libraries to `../game/portal2/bin`. **Keep this development directory
separate from Steam.** Debug and Release publish to the same directory.

The local runtime lives in the top-level `game/` directory, and the game source
code is in `src/game/`. Git ignores local game files, so back up any saves
before cleaning ignored files or deleting the checkout.

## Steam installation

The Release package goes to `build/steam-arm64/Release/` for arm64 or
`build/steam/Release/` for x86_64. It includes your Steamworks runtime.
Keep this directory private.

```text
portal2.sh
portal2_osx
bin/osx64/*.dylib
portal2/bin/osx64/{client,server,matchmaking}.dylib
```

Quit the game. Preview the changes, then install into the default Steam library.

```sh
python3 devtools/install_portal2_macos.py --dry-run
python3 devtools/install_portal2_macos.py
```

For another library pass `--game-dir "/path/to/steamapps/common/Portal 2"`.
Use `--configuration Debug` to install a packaged Debug build.

The installer checks Mach-O architectures with `lipo`. It preserves the original
i386 executable as `portal2_osx.old` and the launcher that selects `bin/osx32`
as `portal2.sh.old`. A 64-bit update creates no new backup. Existing backups
are never overwritten. If a different 32-bit original needs the same backup
name, installation stops before changing the game. Move the conflicting
backup somewhere safe before trying again.

Launch Portal 2 from Steam. The script forwards Steam arguments, selects the
64-bit libraries and adds `-insecure` to keep VAC disabled. The original
`gameinfo.txt`, data, DLCs, settings, saves and osx32 binaries stay in place.
No development directory, custom gameinfo, symlinks or steam_appid.txt are
required. Steam updates or file verification can replace the two launch files.
To revert, restore the backed-up files and remove only the added libraries.

## Local development

For local play, copy the Steam data into `../game`, including `platform`,
`update`, `portal2`, both DLCs and language directories. Exclude the launch
files and all bin directories. The game uses the original search paths and
Steam account, and local runs can sync settings with Steam Cloud.

```sh
python3 devtools/build_portal2_macos.py --run
devtools/launch_portal2_dev.command +map sp_a1_intro1
devtools/launch_portal2_dev.command --intro
devtools/launch_portal2_dev.command --debug --intro
```

`--run` launches the new build with normal video settings. Place game arguments
last. The dev launcher runs the latest VPC output in a window with the console
and skips movies unless given `--intro`. Use `--debug` to build Debug first.
To override the target, put `--arch x86_64` or `--arch arm64` after `--debug`.
Both keep VAC disabled. The dev console log is in `../game/portal2/console.log`.

The development launcher passes through the engine's exit status. A normal
quit returns `3` ([`RUN_OK`](src/common/engine_launcher_api.h#L46)), so a
shell may report a nonzero exit even after a successful session.

## Xcode and packaging

```sh
python3 devtools/build_portal2_macos.py --generate-only
open portal2_arm64.xcodeproj  # Use portal2_osx64.xcodeproj for x86_64
python3 devtools/build_portal2_macos.py --configuration Debug -j 4
python3 devtools/build_portal2_macos.py --package-only
```

Packaging reads `Build/Products/<configuration>` under the target's Derived
Data directory and replaces the corresponding package configuration
(default Release). Keep game data out of the output folder. For builds from
Xcode set Derived Data to the directory in the table above, or build again
with the script.

## Community Test Chambers

Launch the game from Steam with the Steam Overlay enabled. Browse Workshop,
My Workshop, map details and author links open the Steam Overlay through
Steamworks, as in the original game. Steam handles the browser and sign-in.
When the overlay is disabled the game shows its original warning. The
chamber editor remains unavailable on 64-bit macOS.

To test the overlay without installing the build, sign in to Steam first.
The development launcher can load the overlay from the default macOS Steam
installation. Use the following command from `src` for the regular game UI.

```sh
devtools/launch_portal2_dev.command --overlay --normal
```

## Optional prebuilt libraries

The [`src/lib` submodule](https://github.com/dreadcraftteam/portal2_libs)
contains prebuilt libraries for legacy targets. Skip this step for macOS.

If you need these libraries, install [Git LFS](https://git-lfs.com/) and run
the following from the repository root **before the first build**. The macOS
build writes its own files into `src/lib/`, and Git needs an empty directory
to initialize the submodule.

```sh
git lfs install
git submodule update --init -- src/lib
```

The pinned submodule revision stores `.gitattributes` itself as an LFS pointer.
Git may warn that an entry “is not a valid attribute name” and leave LFS
pointers in place of the libraries. Check the files you need before linking.
