#!/usr/bin/env python3
"""Build Portal 2 for macOS and prepare a local installation package for Steam."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

from macos_arch import add_arch, derived, ffmpeg_dir, package_dir
from setup_macos_runtime import validate_runtime

ROOT = Path(__file__).resolve().parents[1]
TOOLS = ROOT / "devtools"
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


def prepare(args, project):
    target = ("--arch", args.arch)
    run(sys.executable, TOOLS / "setup_macos_runtime.py", *target, "--steam-api", args.steam_api)
    run(sys.executable, TOOLS / "setup_protobuf_macos.py", *target, "--configuration", args.configuration)
    ffmpeg = ffmpeg_dir(args.arch) / "install"
    setup = TOOLS / "setup_ffmpeg_macos.py"
    libraries = [ffmpeg / f"lib/lib{name}.a" for name in
                 ("avcodec", "avformat", "avutil", "swscale", "swresample")]
    if any(not lib.is_file() or lib.stat().st_mtime < setup.stat().st_mtime for lib in libraries):
        run(sys.executable, setup, *target)
    os.environ["VPC_JOBS"] = str(args.jobs)
    defines = ["/define:OSXARM64"] if args.arch == "arm64" else []
    run(TOOLS / "bin/vpc", "/osx64", *defines, "/portal2", "+portal2_macos", "/mksln", project.stem)


def package(output, products, arch):
    # Only ship the binaries we build. Steam owns the data, gameinfo and saves.
    if (output / "portal2/gameinfo.txt").exists() or (output / "portal2/SAVE").exists():
        raise SystemExit(f"Refusing to replace game data in {output}")
    validate_runtime(products / "libsteam_api.dylib", arch)
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output.parent) as tmp:
        stage = Path(tmp) / "stage"
        engine = stage / "bin/osx64"
        mod = stage / "portal2/bin/osx64"
        engine.mkdir(parents=True)
        mod.mkdir(parents=True)
        shutil.copy2(TOOLS / "portal2.sh", stage / "portal2.sh")
        for directory, names in ((stage, ["portal2_osx"]),
                                 (engine, [f"{name}.dylib" for name in MODULES]),
                                 (mod, [f"{name}.dylib" for name in GAME_DLLS])):
            for name in names:
                binary = products / name
                if not binary.is_file():
                    raise SystemExit(f"Missing Xcode product: {binary}")
                subprocess.run(["lipo", "-verify_arch", arch, binary], check=True)
                shutil.copy2(binary, directory / name)

        previous = Path(tmp) / "previous"
        if output.exists():
            output.rename(previous)
        try:
            stage.rename(output)
        except OSError:
            if previous.exists():
                previous.rename(output)
            raise
    print(f"Steam installation files: {output}", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    add_arch(parser)
    parser.add_argument("--configuration", choices=("Release", "Debug"), default="Release")
    parser.add_argument("--steam-api", type=Path, help="Steamworks SDK 1.53a libsteam_api.dylib (default: ../game/bin)")
    parser.add_argument("-j", "--jobs", type=int, default=min(8, os.cpu_count() or 1))
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--generate-only", action="store_true", help="Prepare dependencies and the Xcode project")
    mode.add_argument("--package-only", action="store_true", help="Package existing Xcode products")
    parser.add_argument("--run", nargs=argparse.REMAINDER, metavar="GAME_ARG",
                        help="Launch the VPC build in ../game and forward all remaining arguments")
    args = parser.parse_args()
    project = ROOT / ("portal2_arm64.xcodeproj" if args.arch == "arm64" else "portal2_osx64.xcodeproj")
    products = derived(args.arch) / "Build/Products" / args.configuration
    game = ROOT.parent / "game"
    args.steam_api = (args.steam_api or game / "bin/libsteam_api.dylib").expanduser().resolve()
    if args.jobs < 1:
        parser.error("--jobs must be positive")
    if args.run is not None:
        if args.generate_only or args.package_only:
            parser.error("--run requires a build to publish matching binaries to ../game")
        if not (game / "portal2/gameinfo.txt").is_file():
            parser.error("Copy the Portal 2 data to ../game before using --run")
    if not args.package_only:
        if not args.steam_api.is_file():
            parser.error(f"Missing {args.steam_api}. Pass --steam-api with a compatible Steamworks runtime.")
        prepare(args, project)
        if args.generate_only:
            return
        run("xcodebuild", "-quiet", "-jobs", str(args.jobs), "-project", project, "-scheme", "All",
            "-configuration", args.configuration, "-derivedDataPath", derived(args.arch),
            "-destination", "generic/platform=macOS", "CODE_SIGNING_ALLOWED=NO",
            "GCC_WARN_INHIBIT_ALL_WARNINGS=YES", "build")
    package(package_dir(args.arch, args.configuration), products, args.arch)
    if args.run is not None:
        launch = TOOLS / "launch_portal2_dev.command"
        os.execv(launch, [str(launch), "--normal", *args.run])


if __name__ == "__main__":
    try:
        main()
    except subprocess.CalledProcessError as error:
        sys.exit(f"{error.cmd[0]} failed with status {error.returncode}")
