#!/usr/bin/env python3
"""Build pinned, minimal LGPL FFmpeg libraries for the VPC macOS target."""
import argparse
import hashlib
import os
from pathlib import Path
import subprocess
import tarfile
import tempfile
import urllib.request

from macos_arch import add_arch, ffmpeg_dir

parser = argparse.ArgumentParser(description=__doc__)
add_arch(parser)
args = parser.parse_args()
work = ffmpeg_dir(args.arch)
version = "6.1.6"
digest = "d4fcb164028dd3beee5d92c0ac72e46aac6973c75ea12dc14de07bf8f407370a"
work.mkdir(parents=True, exist_ok=True)
archive = work / f"ffmpeg-{version}.tar.xz"
if not archive.exists() or hashlib.sha256(archive.read_bytes()).hexdigest() != digest:
    with tempfile.TemporaryDirectory(dir=work) as staging:
        download = Path(staging) / archive.name
        urllib.request.urlretrieve(f"https://ffmpeg.org/releases/{archive.name}", download)
        if hashlib.sha256(download.read_bytes()).hexdigest() != digest:
            raise SystemExit(f"Incorrect SHA256: {archive}")
        os.replace(download, archive)
source = work / f"ffmpeg-{version}"
if not source.exists():
    with tempfile.TemporaryDirectory(dir=work) as staging:
        with tarfile.open(archive) as tar:
            tar.extractall(staging, filter="data")
        os.replace(Path(staging) / source.name, source)
prefix = work / "install"
build = work / "obj"
build.mkdir(exist_ok=True)
command = [str(source / "configure"), f"--prefix={prefix}", "--arch=aarch64" if args.arch == "arm64" else "--arch=x86_64",
           "--target-os=darwin", "--enable-cross-compile", "--cc=clang", "--cxx=clang++",
           f"--extra-cflags=-arch {args.arch} -mmacosx-version-min=12.0",
           f"--extra-ldflags=-arch {args.arch} -mmacosx-version-min=12.0",
           "--disable-gpl", "--disable-version3", "--disable-nonfree",
           "--disable-autodetect", "--disable-everything", "--disable-asm",
           "--disable-programs", "--disable-doc", "--disable-network",
           "--disable-shared", "--enable-static", "--enable-pic",
           "--disable-avdevice", "--disable-avfilter", "--enable-swresample",
           "--disable-postproc", "--enable-swscale", "--enable-protocol=file",
           "--enable-demuxer=bink,avi", "--enable-decoder=bink,rawvideo,binkaudio_dct,binkaudio_rdft"]
subprocess.run(command, cwd=build, check=True)
subprocess.run(["make", f"-j{min(os.cpu_count() or 2, 8)}"], cwd=build, check=True)
subprocess.run(["make", "install"], cwd=build, check=True)
for library in ("avformat", "avcodec", "swscale", "swresample", "avutil"):
    subprocess.run(["lipo", "-verify_arch", args.arch, str(prefix / f"lib/lib{library}.a")], check=True)
print(f"Prepared FFmpeg {version} at {prefix}; source and licenses retained at {source}")
