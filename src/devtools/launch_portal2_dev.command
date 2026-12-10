#!/bin/sh
# Use the latest prepared runtime; --intro enables startup movies before the console.
set -eu
repo_root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
exec python3 - "$repo_root" "$@" <<'PY'
import json
import os
import pathlib
import sys

root = pathlib.Path(sys.argv[1])
arguments = sys.argv[2:]
intro = arguments[:1] == ["--intro"]
if intro:
    arguments = arguments[1:]
# -dev and -console skip startup movies. Queue these commands after startup instead.
mode = ["+developer", "1", "+showconsole"] if intro else ["-dev", "-novid", "-console"]
try:
    runtime = pathlib.Path(json.loads((root / "build/menu-tests/latest.json").read_text())["directory"])
    executable = runtime / "Portal 2 Native.app/Contents/MacOS/portal2_osx"
    if not executable.is_file():
        raise FileNotFoundError(executable)
    os.chdir(runtime)
    os.execv(str(executable), [str(executable), "-game", "portal2", "-windowed",
             "-w", "1280", "-h", "720", "-nojoy", "-insecure",
             "-profile", "-condebug", "-conclearlog", *mode, *arguments])
except (OSError, ValueError, KeyError) as error:
    sys.exit(f"Cannot launch the prepared Portal 2 runtime: {error}")
PY
