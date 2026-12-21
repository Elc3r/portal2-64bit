#!/bin/sh
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
if [ "${1-}" = --debug ]; then
    shift
    # VPC publishes both configurations to the same game directory.
    build="$root/devtools/build_portal2_macos.py"
    if [ "${1-}" = --arch ]; then
        python3 "$build" --configuration Debug --arch "${2:?Expected arm64 or x86_64 after --arch}"
        shift 2
    else
        python3 "$build" --configuration Debug
    fi
fi
cd "$root/../game"
if [ ! -x ./portal2_osx ] || [ ! -f portal2/gameinfo.txt ]; then
    echo "Build Portal 2 and place a copy of the game data in ../game first." >&2
    exit 1
fi
export SteamAppId=620
if [ "${1-}" = --overlay ]; then
    shift
    # Steam normally supplies this when launching the installed game.
    overlay="$HOME/Library/Application Support/Steam/Steam.AppBundle/Steam/Contents/MacOS/gameoverlayrenderer.dylib"
    if [ ! -f "$overlay" ]; then
        echo "Steam Overlay not found in the default macOS Steam installation." >&2
        exit 1
    fi
    export SteamGameId=620
    export DYLD_INSERT_LIBRARIES="$overlay${DYLD_INSERT_LIBRARIES:+:$DYLD_INSERT_LIBRARIES}"
    export STEAM_DYLD_INSERT_LIBRARIES="$overlay"
    set -- "$@" -nobreakpad
fi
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
