#!/bin/sh
# Use the latest prepared runtime, with startup movies disabled and console enabled.
set -eu
repo_root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
exec python3 - "$repo_root" "$@" <<'PY'
import json
import os
import pathlib
import sys

root = pathlib.Path(sys.argv[1])
try:
    runtime = pathlib.Path(json.loads((root / "build/menu-tests/latest.json").read_text())["directory"])
    executable = runtime / "Portal 2 Native.app/Contents/MacOS/portal2_osx"
    if not executable.is_file():
        raise FileNotFoundError(executable)
    os.chdir(runtime)
    os.execv(str(executable), [str(executable), "-game", "portal2", "-windowed",
             "-w", "1280", "-h", "720", "-nojoy", "-dev", "-novid", "-console",
             "-profile", "-condebug", "-conclearlog", *sys.argv[2:]])
except (OSError, ValueError, KeyError) as error:
    sys.exit(f"Cannot launch the prepared Portal 2 runtime: {error}")
PY
