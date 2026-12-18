#!/bin/sh
# --intro queues the console after the movies, since -dev and -console skip them.
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
config=Release
if [ "${1-}" = --debug ]; then
    config=Debug
    shift
fi
launch="$root/build/macos/$config/Portal 2.app/Contents/MacOS/launch"
if [ ! -x "$launch" ]; then
    echo "Build first with python3 devtools/build_portal2_macos.py --configuration $config" >&2
    exit 1
fi
if [ "${1-}" = --intro ]; then
    shift
    set -- +developer 1 +showconsole "$@"
else
    set -- -dev -novid -console "$@"
fi
exec "$launch" -profile -condebug -conclearlog "$@"
