#!/usr/bin/env python3
"""Stage a local Steamworks runtime for macOS builds without tracking the binary."""
import argparse
import hashlib
from pathlib import Path
import shutil
import subprocess

from macos_arch import add_arch, derived

# SDK 1.53a resolves the C++ interfaces through SteamInternal_ContextInit.
REQUIRED_EXPORTS = {
    'SteamAPI_GetHSteamPipe',
    'SteamAPI_GetHSteamUser',
    'SteamAPI_InitSafe',
    'SteamAPI_RegisterCallResult',
    'SteamAPI_RegisterCallback',
    'SteamAPI_RestartAppIfNecessary',
    'SteamAPI_RunCallbacks',
    'SteamAPI_SetMiniDumpComment',
    'SteamAPI_SetTryCatchCallbacks',
    'SteamAPI_Shutdown',
    'SteamAPI_UnregisterCallResult',
    'SteamAPI_UnregisterCallback',
    'SteamAPI_UseBreakpadCrashHandler',
    'SteamGameServer_GetHSteamPipe',
    'SteamGameServer_GetHSteamUser',
    'SteamGameServer_RunCallbacks',
    'SteamGameServer_Shutdown',
    'SteamInternal_ContextInit',
    'SteamInternal_CreateInterface',
    'SteamInternal_FindOrCreateGameServerInterface',
    'SteamInternal_FindOrCreateUserInterface',
    'SteamInternal_GameServer_Init',
}

# The previous 1.52 runtime has the same loader symbols. Check the versioned
# flat API too so an old development copy cannot silently enter the package.
SDK_EXPORTS = {'SteamAPI_SteamInput_v006', 'SteamAPI_SteamUGC_v016'}


def validate_runtime(source, arch):
    if not source.is_file():
        raise SystemExit(f'Missing Steam API runtime: {source}')
    if subprocess.run(['lipo', '-verify_arch', arch, source]).returncode:
        raise SystemExit(f'{source} must contain a {arch} slice')
    exports = subprocess.check_output(['nm', '-arch', arch, '-gjU', source], text=True)
    missing = (REQUIRED_EXPORTS | SDK_EXPORTS) - {name.removeprefix('_') for name in exports.splitlines()}
    if missing:
        raise SystemExit(f'{source} is missing {", ".join(sorted(missing))}. '
                         'Rebuild with --steam-api pointing to redistributable_bin/osx/libsteam_api.dylib '
                         'from Steamworks SDK 1.53a.')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--steam-api', required=True, type=Path,
                        help='Steamworks SDK 1.53a redistributable_bin/osx/libsteam_api.dylib')
    add_arch(parser)
    args = parser.parse_args()
    source = args.steam_api.expanduser().resolve()
    validate_runtime(source, args.arch)
    root = Path(__file__).resolve().parent.parent
    products = derived(args.arch) / 'Build/Products'
    for directory in (root / 'lib/public/osx64', root.parent / 'game/bin', products / 'Debug', products / 'Release'):
        directory.mkdir(parents=True, exist_ok=True)
        destination = directory / 'libsteam_api.dylib'
        if destination.resolve() != source:
            shutil.copy2(source, destination)
        print(destination)
    print(f'Source SHA256: {hashlib.sha256(source.read_bytes()).hexdigest()}')


if __name__ == '__main__':
    main()
