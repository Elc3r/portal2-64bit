#!/bin/sh
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
if [ "${1-}" = --debug ]; then
    shift
    # VPC publishes both configurations to the same game directory.
    python3 "$root/devtools/build_portal2_macos.py" --configuration Debug
fi
cd "$root/../game"
if [ ! -x ./portal2_osx ] || [ ! -f portal2/gameinfo.txt ]; then
    echo "Build Portal 2 and place a copy of the game data in ../game first." >&2
    exit 1
fi
export SteamAppId=620
export DYLD_LIBRARY_PATH="$PWD/bin:$PWD/portal2/bin${DYLD_LIBRARY_PATH:+:$DYLD_LIBRARY_PATH}"
if [ "${1-}" = --normal ]; then
    shift
else
    # -dev and -console skip movies. Queue the console after startup with --intro.
    if [ "${1-}" = --intro ]; then
        shift
        set -- +developer 1 +showconsole "$@"
    else
        set -- -dev -novid -console "$@"
    fi
    set -- -windowed -w 1280 -h 720 -nojoy -profile -condebug -conclearlog "$@"
fi
exec ./portal2_osx -game portal2 -insecure "$@"
