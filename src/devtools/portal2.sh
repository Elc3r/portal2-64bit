#!/bin/bash
# Steam starts this script from the installation root with -game portal2 -steam.
set -e
cd "$(dirname "$0")"
case "$(uname -s)" in
    Darwin)
        # macOS strips DYLD_* when launching /bin/bash. Steam passes its overlay
        # through a separate variable so we can restore it for the game.
        if [[ -n ${STEAM_DYLD_INSERT_LIBRARIES:-} && -z ${DYLD_INSERT_LIBRARIES:-} ]]; then
            export DYLD_INSERT_LIBRARIES="$STEAM_DYLD_INSERT_LIBRARIES"
        fi
        export DYLD_LIBRARY_PATH="$PWD/bin/osx64:$PWD/portal2/bin/osx64${DYLD_LIBRARY_PATH:+:$DYLD_LIBRARY_PATH}"
        executable=${GAMEEXE:-portal2_osx}
        # -nobreakpad: Steam's bundled Breakpad trips an EXC_GUARD on current
        # macOS and kills the process while hiding the real faulting thread.
        # -condebug: keep portal2/console.log for post-crash forensics.
        set -- -insecure -nobreakpad -condebug "$@"
        ;;
    Linux)
        export LD_LIBRARY_PATH="$PWD/bin/linux32${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
        executable=${GAMEEXE:-portal2_linux}
        ;;
    *) echo "Unsupported platform" >&2; exit 1 ;;
esac

ulimit -n 2048 || true
# The engine requests a restart by returning 42.
status=42
while [[ $status == 42 ]]; do
    status=0
    ${GAME_DEBUGGER:-} "$PWD/$executable" "$@" || status=$?
done
exit "$status"
