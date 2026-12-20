"""Shared target selection for the macOS build and installer."""
from pathlib import Path
import platform
import subprocess

BUILD = Path(__file__).resolve().parents[1] / "build"


def default_arch():
    if platform.machine() == "arm64":
        return "arm64"
    # Under Rosetta, Python reports x86_64 even on Apple Silicon.
    if platform.system() == "Darwin":
        result = subprocess.run(["/usr/sbin/sysctl", "-n", "hw.optional.arm64"], capture_output=True)
        if result.returncode == 0 and result.stdout.strip() == b"1":
            return "arm64"
    return "x86_64"


def add_arch(parser):
    parser.add_argument("--arch", choices=("x86_64", "arm64"), default=default_arch(),
                        help="Target architecture (default on this Mac: %(default)s)")


def derived(arch):
    return BUILD / ("xcode-arm64" if arch == "arm64" else "xcode-intel")


def ffmpeg_dir(arch):
    return BUILD / ("ffmpeg-arm64" if arch == "arm64" else "ffmpeg-intel")


def package_dir(arch, configuration):
    return BUILD / ("steam-arm64" if arch == "arm64" else "steam") / configuration
