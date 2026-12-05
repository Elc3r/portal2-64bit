#!/usr/bin/env python3
"""Prepare configuration-matched static archives and build the Intel VPC server."""
import argparse
import fcntl
import hashlib
import json
from pathlib import Path
import shutil
import subprocess

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--configuration", choices=("Debug", "Release"), default="Release")
parser.add_argument("--prepare-only", action="store_true", help="Prepare external archives for the selected Xcode configuration")
parser.add_argument("--errors-only", action="store_true", help="Suppress compiler warnings for this build invocation")
args = parser.parse_args()
root = Path(__file__).resolve().parent.parent
project = root / "server_osx64.xcodeproj"
if not project.is_dir():
    parser.error("Generate server_osx64.xcodeproj with VPC first")
objects = json.loads(subprocess.check_output(["plutil", "-convert", "json", "-o", "-", str(project / "project.pbxproj")]))["objects"]
try:
    target = next(item for item in objects.values() if item.get("isa") == "PBXNativeTarget" and item.get("name") == "server (portal 2)")
except StopIteration:
    parser.error("Missing Portal 2 server target in the generated project")
products = root / "build/xcode-intel/Build/Products" / args.configuration
allowed = {root / "lib/public/osx64", root / "lib/common/osx64"}
archives = {}
native = []
for phase_id in target["buildPhases"]:
    # The legacy generator can list an absent empty resource phase.
    phase = objects.get(phase_id, {})
    if phase.get("isa") != "PBXFrameworksBuildPhase":
        continue
    for build_id in phase["files"]:
        item = objects[objects[build_id]["fileRef"]]
        if item.get("explicitFileType") != "archive.ar":
            continue
        if item.get("sourceTree") == "BUILT_PRODUCTS_DIR":
            native.append(item["path"])
            continue
        destination = Path(item["path"])
        if destination.parent not in allowed or destination.parent.resolve() not in allowed:
            parser.error(f"Unexpected external archive location: {destination}")
        product_name = destination.name if destination.name.startswith("lib") else "lib" + destination.name
        source = products / product_name
        if not source.is_file():
            parser.error(f"Build the {args.configuration} dependency first: missing {source}")
        archives[destination] = source

def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()

report_dir = root / "build/server-build" / args.configuration
report_dir.mkdir(parents=True, exist_ok=True)
# The published archives and DerivedData are shared by both configurations.
# Refuse a concurrent invocation before replacing any dependency.
lock_path = root / "build/xcode-intel/server-build.lock"
lock_path.parent.mkdir(parents=True, exist_ok=True)
lock = lock_path.open("a")
try:
    fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
except BlockingIOError:
    parser.error("Another server helper is preparing/building; run configurations sequentially")
(report_dir / "report.json").unlink(missing_ok=True)
report = {"configuration": args.configuration, "external_archives": [], "native_products": sorted(set(native))}
for destination, source in sorted(archives.items()):
    checksum = digest(source)
    if destination.is_symlink() or not destination.is_file() or digest(destination) != checksum:
        destination.parent.mkdir(parents=True, exist_ok=True)
        temporary = destination.with_name(destination.name + ".preparing")
        shutil.copyfile(source, temporary)
        temporary.replace(destination)
    report["external_archives"].append({"product": str(source), "published": str(destination), "sha256": checksum})
print(f"Prepared {len(archives)} external {args.configuration} archives for the server", flush=True)
report["prepare_only"] = args.prepare_only
exit_code = 0
if not args.prepare_only:
    command = ["xcodebuild", "-quiet", "-jobs", "8", "-project", str(project), "-scheme", "server (portal 2)",
               "-configuration", args.configuration, "-derivedDataPath", str(root / "build/xcode-intel"),
               "-destination", "generic/platform=macOS", "CODE_SIGNING_ALLOWED=NO"]
    if args.errors_only:
        command.append("GCC_WARN_INHIBIT_ALL_WARNINGS=YES")
    command.append("build")
    report["build_command"] = command
    exit_code = subprocess.run(command, cwd=root).returncode
    report["build_exit_code"] = exit_code
    # No producer may replace an external dependency with a different profile.
    for item in report["external_archives"]:
        if digest(Path(item["published"])) != item["sha256"]:
            raise SystemExit(f"External archive changed during the build: {item['published']}")
(report_dir / "report.json").write_text(json.dumps(report, indent=2) + "\n")
raise SystemExit(exit_code)
