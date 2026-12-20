#!/usr/bin/env python3
"""Build the vendored Protobuf 2.3.0 compiler and target runtime for VPC."""
import argparse
import json
import os
from pathlib import Path
import platform
import shutil
import subprocess

from macos_arch import add_arch, derived

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--configuration", choices=("Debug", "Release"), default="Release")
add_arch(parser)
args = parser.parse_args()
root = Path(__file__).resolve().parent.parent
work = root / "build/protobuf-macos"
source = work / "source"
vendored = root / "thirdparty/protobuf-2.3.0"
# Normalize the archived CRLF scripts in a build copy; keep original sources intact.
refresh_autotools = False
for path in vendored.rglob("*"):
    destination = source / path.relative_to(vendored)
    if path.is_dir():
        destination.mkdir(parents=True, exist_ok=True)
    elif path.is_file():
        data = path.read_bytes()
        if b"\0" not in data:
            data = data.replace(b"\r\n", b"\n")
        if not destination.is_file() or destination.read_bytes() != data:
            destination.parent.mkdir(parents=True, exist_ok=True)
            destination.write_bytes(data)
            shutil.copystat(path, destination)
            if path.name == "configure" or path.suffix in (".ac", ".am", ".m4", ".in"):
                refresh_autotools = True
# Checkout timestamps can make Automake regenerate the vendored configure
# script concurrently from multiple make jobs. Use the shipped scripts.
if refresh_autotools:
    for name in ("aclocal.m4", "configure", "config.h.in", "Makefile.in", "src/Makefile.in"):
        (source / name).touch(exist_ok=True)

build_triplet = "arm-apple-darwin" if platform.machine() == "arm64" else "x86_64-apple-darwin"
jobs = f"-j{min(os.cpu_count() or 2, 8)}"
target = work / "arm64" if args.arch == "arm64" else work
for name in ("host", args.configuration):
    directory = (work if name == "host" else target) / name
    directory.mkdir(parents=True, exist_ok=True)
    env = os.environ.copy()
    env.update(CC="xcrun clang", CXX="xcrun clang++")
    flags = "-std=gnu++11 -Wno-deprecated-declarations"
    if name == "host":
        flags += " -O2"
    else:
        # Each game DLL links its own static runtime. Keep its globals and weak
        # inline helpers local, as VPC does for the other engine libraries.
        target_flags = f"-arch {args.arch} -mmacosx-version-min=12.0"
        flags += f" {target_flags} -fPIC -fvisibility=hidden -fvisibility-inlines-hidden"
        flags += " -O0 -g" if name == "Debug" else " -O2 -DNDEBUG"
        env.update(CFLAGS=target_flags, LDFLAGS=target_flags)
    env["CXXFLAGS"] = flags
    command = ["sh", str(source / "configure"), f"--build={build_triplet}",
               "--disable-shared", "--enable-static", "--disable-dependency-tracking", "--without-zlib"]
    if name != "host":
        host = "arm" if args.arch == "arm64" else "x86_64"
        command.append(f"--host={host}-apple-darwin")
    settings = {"configure": command, **{key: env.get(key, "") for key in ("CC", "CXX", "CFLAGS", "CXXFLAGS", "LDFLAGS")}}
    stamp = directory / "configure-settings.json"
    previous = json.loads(stamp.read_text()) if stamp.is_file() else None
    configured = (directory / "Makefile").is_file()
    if not configured or previous != settings:
        subprocess.run(command, cwd=directory, env=env, check=True)
        # Automake doesn't rebuild existing objects when only CXXFLAGS change.
        if configured:
            subprocess.run(["make", "-C", "src", "clean"], cwd=directory, check=True)
        stamp.write_text(json.dumps(settings, indent=2) + "\n")
    subprocess.run(["make", "-C", "src", jobs, "protoc" if name == "host" else "libprotobuf.la"], cwd=directory, check=True)
version = subprocess.run([str(work / "host/src/protoc"), "--version"], capture_output=True, text=True)
# This release reports informational --version/--help as exit 1.
if version.returncode not in (0, 1) or version.stdout.strip() != "libprotoc 2.3.0":
    raise SystemExit(f"Unexpected protoc: {version.stdout}{version.stderr}")
print(version.stdout.strip())
library = target / args.configuration / "src/.libs/libprotobuf.a"
subprocess.run(["lipo", "-verify_arch", args.arch, str(library)], check=True)
products = derived(args.arch) / "Build/Products" / args.configuration
products.mkdir(parents=True, exist_ok=True)
shutil.copy2(library, products / "libprotobuf.a")
published = root / "lib/public/osx64"
published.mkdir(parents=True, exist_ok=True)
shutil.copy2(library, published / "libprotobuf.a")
print(f"Prepared native protoc and {args.configuration} {args.arch} Protobuf 2.3.0: {products / 'libprotobuf.a'}")
