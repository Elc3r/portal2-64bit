#!/usr/bin/env python3
"""Build the Intel Portal 2 application from a single VPC-generated Xcode project."""
import argparse
import os
from pathlib import Path
import plistlib
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
TOOLS = ROOT / "devtools"
BUILD = ROOT / "build"
DERIVED = BUILD / "xcode-intel"
PROJECT = ROOT / "portal2_osx64.xcodeproj"
GAME_DLLS = ("client", "server", "matchmaking")
MODULES = """
    datacache engine filesystem_stdio inputsystem launcher libsteam_api libtier0
    libtogl libvstdlib localize materialsystem scenefilecache shaderapidx9
    soundemittersystem stdshader_dbg stdshader_dx9 studiorender valve_avi
    vaudio_minimp3 vaudio_speex vgui2 vguimatsurface vphysics vscript
""".split()


def run(*command):
    print("+", *command, flush=True)
    subprocess.run(command, cwd=ROOT, check=True)


def prepare(args):
    run(sys.executable, TOOLS / "setup_macos_runtime.py", "--steam-api", args.steam_api)
    run(sys.executable, TOOLS / "setup_protobuf_macos.py", "--configuration", args.configuration)
    ffmpeg = BUILD / "ffmpeg-intel/install"
    setup = TOOLS / "setup_ffmpeg_macos.py"
    libraries = [ffmpeg / f"lib/lib{name}.a" for name in
                 ("avcodec", "avformat", "avutil", "swscale", "swresample")]
    if any(not lib.is_file() or lib.stat().st_mtime < setup.stat().st_mtime for lib in libraries):
        run(sys.executable, setup)
    os.environ["VPC_JOBS"] = str(args.jobs)
    run(TOOLS / "bin/vpc", "/osx64", "/portal2", "+portal2_macos", "/mksln", PROJECT.stem)


def stage_content(runtime, game, userdata):
    # The first game search path is writable. Never expose legacy Steam DLLs
    # through the other search paths, including the two DLC directories.
    mod = runtime / "portal2"
    mod.mkdir()
    userdata.mkdir(exist_ok=True)
    for name in ("cfg", "SAVE"):
        directory = userdata / name
        if not directory.exists():
            if name == "cfg":
                shutil.copytree(game / "portal2/cfg", directory)
            else:
                directory.mkdir()
        (mod / name).symlink_to(directory, target_is_directory=True)
    # The audio system opens the master index directly under MOD. Use the
    # newest DLC cache, keeping the original read-only from the game's view.
    cache = mod / "maps/soundcache"
    cache.mkdir(parents=True)
    for index in (game / "portal2_dlc2/maps/soundcache").glob("_master*.cache"):
        shutil.copy2(index, cache / index.name)
    paths = ['Game "|gameinfo_path|."']
    for name in ("portal2_dlc2", "portal2_dlc1", "portal2"):
        assets = runtime / "assets" / name
        assets.mkdir(parents=True)
        for source in (game / name).iterdir():
            if source.name.lower() in ("bin", "save", ".ds_store"):
                continue
            (assets / source.name).symlink_to(source)
            if name == "portal2" and source.is_file() and source.suffix in (".cfg", ".txt", ".inf", ".rad") and source.name != "gameinfo.txt":
                shutil.copy2(source, mod / source.name)
        paths.append(f'Game "|gameinfo_path|../assets/{name}"')
    (mod / "gameinfo.txt").write_text(
        '"GameInfo" { game "PORTAL 2" title "PORTAL 2" FileSystem { SteamAppId 620 SearchPaths {\n'
        + "\n".join(paths) + "\n} } }\n")
    shutil.copytree(game / "platform", runtime / "platform", ignore=shutil.ignore_patterns("config", "bin"))
    (runtime / "steam_appid.txt").write_text("620\n")


def package(app, products, game):
    files = ["portal2_osx", *(name + ".dylib" for name in (*MODULES, *GAME_DLLS))]
    for name in files:
        binary = products / name
        if not binary.is_file():
            raise SystemExit(f"Missing Xcode product: {binary}")
        subprocess.run(["lipo", "-verify_arch", "x86_64", binary], check=True)

    app.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=app.parent) as tmp:
        bundle = Path(tmp) / app.name
        runtime = bundle / "Contents/MacOS"
        (runtime / "bin").mkdir(parents=True)
        stage_content(runtime, game, app.parent / "userdata")
        modbin = runtime / "portal2/bin"
        modbin.mkdir()
        for name in files:
            dest = runtime / name if name == "portal2_osx" else runtime / "bin" / name
            shutil.copy2(products / name, dest)
        for name in (*GAME_DLLS, "libsteam_api", "libtier0", "libvstdlib"):
            (modbin / f"{name}.dylib").symlink_to(f"../../bin/{name}.dylib")

        with (bundle / "Contents/Info.plist").open("wb") as stream:
            plistlib.dump(dict(CFBundleName="Portal 2", CFBundleIdentifier="local.portal2src.game",
                               CFBundleExecutable="launch", CFBundlePackageType="APPL",
                               CFBundleVersion="1", CFBundleShortVersionString="1.0",
                               LSMinimumSystemVersion="12.0", NSHighResolutionCapable=True,
                               NSMicrophoneUsageDescription="Portal 2 uses the microphone for voice chat."),
                          stream)
        launch = runtime / "launch"
        launch.write_text("""#!/bin/sh
set -eu
cd "$(dirname "$0")"
exec "$PWD/portal2_osx" -game portal2 -windowed -w 1280 -h 720 -nojoy -insecure "$@"
""")
        launch.chmod(0o755)
        previous = Path(tmp) / "previous.app"
        if app.exists():
            app.rename(previous)
        try:
            bundle.rename(app)
        except OSError:
            if previous.exists():
                previous.rename(app)
            raise
    print(f"Built {app}", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--configuration", choices=("Release", "Debug"), default="Release")
    parser.add_argument("--game-dir", type=Path, default=ROOT.parent / "game",
                        help="Directory containing platform, portal2 and both DLCs")
    parser.add_argument("--steam-api", type=Path, help="Intel libsteam_api.dylib (default: GAME_DIR/bin)")
    parser.add_argument("-j", "--jobs", type=int, default=min(8, os.cpu_count() or 1))
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--generate-only", action="store_true", help="Prepare dependencies and the Xcode project")
    mode.add_argument("--package-only", action="store_true", help="Package existing Xcode products")
    parser.add_argument("--run", nargs=argparse.REMAINDER, metavar="GAME_ARG",
                        help="Launch the app and forward all remaining arguments")
    args = parser.parse_args()
    args.game_dir = args.game_dir.expanduser().resolve()
    args.steam_api = (args.steam_api or args.game_dir / "bin/libsteam_api.dylib").expanduser().resolve()
    if args.jobs < 1:
        parser.error("--jobs must be positive")
    if args.generate_only and args.run is not None:
        parser.error("--run requires a packaged app")
    if not args.generate_only:
        for item in ("platform", "portal2/cfg", "portal2/pak01_dir.vpk",
                     "portal2_dlc1/pak01_dir.vpk", "portal2_dlc2/pak01_dir.vpk",
                     "portal2_dlc2/maps/soundcache/_master.cache"):
            if not (args.game_dir / item).exists():
                parser.error(f"Missing {args.game_dir / item}. Set --game-dir to your local Portal 2 data.")
    if not args.package_only:
        if not args.steam_api.is_file():
            parser.error(f"Missing {args.steam_api}. Pass --steam-api with an Intel Steamworks runtime.")
        prepare(args)
        if args.generate_only:
            return
        run("xcodebuild", "-quiet", "-jobs", str(args.jobs), "-project", PROJECT, "-scheme", "All",
            "-configuration", args.configuration, "-derivedDataPath", DERIVED,
            "-destination", "generic/platform=macOS", "CODE_SIGNING_ALLOWED=NO",
            "GCC_WARN_INHIBIT_ALL_WARNINGS=YES", "build")
    app = BUILD / "macos" / args.configuration / "Portal 2.app"
    package(app, DERIVED / "Build/Products" / args.configuration, args.game_dir)
    if args.run is not None:
        launch = app / "Contents/MacOS/launch"
        os.execv(launch, [str(launch), *args.run])


if __name__ == "__main__":
    try:
        main()
    except subprocess.CalledProcessError as error:
        sys.exit(f"{error.cmd[0]} failed with status {error.returncode}")
