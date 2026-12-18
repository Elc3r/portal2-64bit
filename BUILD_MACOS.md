# Portal 2 for Intel macOS

Use Xcode with the macOS SDK, Python 3.12 or later and a checkout without spaces
in its path. On Apple Silicon install Rosetta to run the x86_64 game. Start
Steam with an account that owns Portal 2.

## Build

Run from the repository root. Supply a local x86_64 Steamworks library with
the legacy API. The original i386 library cannot be used.

```sh
python3 devtools/build_portal2_macos.py --steam-api "/path/to/libsteam_api.dylib"
```

Later builds can use the copy in `../game/bin/libsteam_api.dylib` by default.
The script prepares Protobuf and VPC, downloads and verifies FFmpeg 6.1.6 on
first use and builds the All scheme of `portal2_osx64.xcodeproj`.

VPC publishes the executable to `../game`, engine libraries to `../game/bin`
and game libraries to `../game/portal2/bin`. **Keep this development directory
separate from Steam.** Debug and Release publish to the same directory.

## Steam installation

The build also creates `build/steam/Release/` containing only these files.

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
as `portal2.sh.old`. An x86_64 update creates no new backup. Existing backups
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
Steam account. Local runs can sync settings with Steam Cloud. Previous
development saves under `build/macos/Release/userdata/SAVE` can be copied into
`../game/portal2/SAVE` without overwriting existing saves.

```sh
python3 devtools/build_portal2_macos.py --run
devtools/launch_portal2_dev.command +map sp_a1_intro1
devtools/launch_portal2_dev.command --intro
devtools/launch_portal2_dev.command --debug --intro
```

`--run` launches the new build with normal video settings. Place game arguments
last. The dev launcher runs the latest VPC output in a window with the console
and skips movies unless given `--intro`. Its `--debug` option builds Debug first.
Both keep VAC disabled. The dev console log is in `../game/portal2/console.log`.

## Xcode and packaging

```sh
python3 devtools/build_portal2_macos.py --generate-only
open portal2_osx64.xcodeproj
python3 devtools/build_portal2_macos.py --configuration Debug -j 4
python3 devtools/build_portal2_macos.py --package-only
```

These commands are independent. Packaging uses the selected configuration
(default Release) from `build/xcode-intel/Build/Products/<configuration>` and
replaces `build/steam/<configuration>`. Keep game data out of the output folder.
For builds from Xcode set Derived Data to `build/xcode-intel` before using
`--package-only`, or build again with the script.
