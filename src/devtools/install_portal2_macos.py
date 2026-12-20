#!/usr/bin/env python3
"""Install the macOS build over a local Steam copy of Portal 2."""
import argparse
import filecmp
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

from build_portal2_macos import GAME_DLLS, MODULES
from macos_arch import add_arch, package_dir

DEFAULT_GAME = Path.home() / "Library/Application Support/Steam/steamapps/common/Portal 2"


def architectures(path):
    result = subprocess.run(["lipo", "-archs", path], capture_output=True, text=True)
    if result.returncode:
        raise ValueError(f"Cannot identify architecture of {path}: {result.stderr.strip()}")
    return set(result.stdout.split())


def original(path):
    if path.name == "portal2.sh":
        # A shell script has no Mach-O header. Identify the library path it sets.
        script = path.read_bytes()
        if b"bin/osx64" in script:
            return False
        if b"bin/osx32" in script:
            return True
    else:
        arch = architectures(path)
        if arch & {"x86_64", "arm64"}:
            return False
        if arch == {"i386"}:
            return True
    raise ValueError(f"Unrecognized installed file, refusing to replace {path}")


def plan(build, game, arch):
    if not (game / "portal2/gameinfo.txt").is_file() or not (game / "portal2_osx").is_file():
        raise ValueError(f"Expected a Portal 2 Mac installation at {game}")
    # Restrict installation to the build manifest, even if other files were
    # placed in the output directory. Publish the launch files last.
    paths = [Path("bin/osx64") / f"{name}.dylib" for name in MODULES]
    paths += [Path("portal2/bin/osx64") / f"{name}.dylib" for name in GAME_DLLS]
    paths += [Path("portal2_osx"), Path("portal2.sh")]
    changes = []
    for rel in paths:
        src, dst = build / rel, game / rel
        if not src.is_file() or src.is_symlink():
            raise ValueError(f"Missing or invalid build file: {src}")
        if rel.name == "portal2.sh":
            if b"bin/osx64" not in src.read_bytes():
                raise ValueError(f"Expected the osx64 launcher at {src}")
        elif arch not in architectures(src):
            raise ValueError(f"Missing {arch} architecture in {src}")
        if rel.parent == Path(".") and not os.access(src, os.X_OK):
            raise ValueError(f"Not executable: {src}")
        if dst.resolve() != dst or dst.is_symlink():
            raise ValueError(f"Refusing to follow an installation symlink: {dst}")
        backup = None
        if dst.exists():
            if filecmp.cmp(src, dst, shallow=False) and (src.stat().st_mode == dst.stat().st_mode):
                continue
            if original(dst):
                old = dst.with_name(dst.name + ".old")
                if old.is_symlink() or (old.exists() and not filecmp.cmp(dst, old, shallow=False)):
                    raise ValueError(f"Conflicting backup, refusing to overwrite {old}")
                if not old.exists():
                    backup = old
        changes.append((src, dst, backup))
    return changes


def install(game, changes):
    # Stage on the destination volume. Keep the previous versions until the
    # last rename succeeds, including when updating an existing 64-bit build.
    with tempfile.TemporaryDirectory(dir=game) as tmp:
        staged = []
        for i, (src, dst, backup) in enumerate(changes):
            dst.parent.mkdir(parents=True, exist_ok=True)
            new = Path(tmp) / f"{i}.new"
            shutil.copy2(src, new)
            previous = None
            if dst.exists():
                previous = Path(tmp) / f"{i}.previous"
                shutil.copy2(dst, previous)
                if backup:
                    os.link(previous, backup)  # Atomic, never replaces an existing .old.
            staged.append((new, dst, previous))
        applied = []
        try:
            for new, dst, previous in staged:
                new.replace(dst)
                applied.append((dst, previous))
        except OSError:
            for dst, previous in reversed(applied):
                if previous:
                    previous.replace(dst)
                else:
                    dst.unlink()
            raise


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    add_arch(parser)
    parser.add_argument("--game-dir", type=Path, default=DEFAULT_GAME, help="Steam Portal 2 directory")
    parser.add_argument("--configuration", choices=("Release", "Debug"), default="Release")
    parser.add_argument("--dry-run", action="store_true", help="Check all files without installing")
    args = parser.parse_args()
    game = args.game_dir.expanduser().resolve()
    print(f"Portal 2: {game}")
    changes = plan(package_dir(args.arch, args.configuration), game, args.arch)
    for _, dst, backup in changes:
        if backup:
            print(f"Backup: {backup.relative_to(game)}")
        print(f"Install: {dst.relative_to(game)}")
    if args.dry_run:
        print(f"Dry run: {len(changes)} files would change.")
    elif changes:
        install(game, changes)
        print(f"Installed {len(changes)} files.")
    else:
        print("Already up to date.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError) as error:
        sys.exit(f"Installation failed: {error}")
