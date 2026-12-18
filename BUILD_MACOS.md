# Portal 2 for macOS (Intel x86_64)

Use a checkout without spaces in its path. Install Xcode with the macOS SDK and
select it with `xcode-select`. Use Python 3.12 or later. On Apple Silicon install
Rosetta to run the Intel game. Start Steam with an account that owns Portal 2.

## Local build

Put a copy of the game data in `../game` next to this checkout. It must contain
`platform`, `portal2`, `portal2_dlc1` and `portal2_dlc2`, including the sound
cache from DLC 2. Supply an x86_64 Steamworks runtime with the legacy API at
`../game/bin/libsteam_api.dylib`. The original 32-bit Mac library won't work.

Run from the repository root.

```sh
python3 devtools/build_portal2_macos.py --run
```

Omit `--run` to build only. The script prepares Protobuf, builds VPC and
downloads and verifies FFmpeg 6.1.6 on first use. VPC generates
`portal2_osx64.xcodeproj`. Xcode builds the All scheme. The script checks each
binary for x86_64 and packages `build/macos/Release/Portal 2.app`.

To use another data directory and a separate Steamworks library, pass both paths.

```sh
python3 devtools/build_portal2_macos.py --game-dir "/path/to/Portal 2" --steam-api "/path/to/libsteam_api.dylib"
```

VPC still writes binaries into `../game` even with `--game-dir`. Keep that
directory separate from the Steam installation. The app links to local assets,
so keep the data directory in place. Rebuild after moving it. Close the game
before packaging. Settings and saves persist in `build/macos/Release/userdata`
across repackaging. Back them up before deleting `build`. To migrate old saves,
copy the old runtime's `portal2/SAVE` contents into `userdata/SAVE`.

## Development

```sh
python3 devtools/build_portal2_macos.py --generate-only
open portal2_osx64.xcodeproj
python3 devtools/build_portal2_macos.py --configuration Debug -j 4
python3 devtools/build_portal2_macos.py --package-only
devtools/launch_portal2_dev.command +map sp_a1_intro1
devtools/launch_portal2_dev.command --intro
devtools/launch_portal2_dev.command --debug --intro
```

These commands are independent. Debug uses its own app and userdata under
`build/macos/Debug`. Use the same configuration for building and packaging.
`--package-only` reads `build/xcode-intel/Build/Products/<configuration>`.
If building in Xcode, use `build/xcode-intel` as the project's Derived Data
directory or run the build script again to update its products.

The dev launcher skips movies by default and writes `portal2/console.log`
under the app's `Contents/MacOS`. Copy the log before repackaging.
Both launchers use `-insecure` to keep VAC disabled. Place game arguments
after `--run` or after the dev launcher's options.
