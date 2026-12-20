#!/usr/bin/env python3
"""Stage a local Steamworks runtime for macOS builds without tracking the binary."""
import argparse
import hashlib
from pathlib import Path
import shutil
import subprocess

from macos_arch import add_arch, derived

# Strong imports of the game and engine modules. The two Steam Controller
# functions in inputsystem/steamcontroller.cpp are weak imports with a fallback.
REQUIRED_EXPORTS = {
    'GetHSteamPipe',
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
    'SteamClient',
    'SteamGameServer_GetHSteamPipe',
    'SteamGameServer_GetHSteamUser',
    'SteamGameServer_GetIPCCallCount',
    'SteamGameServer_InitSafe',
    'SteamGameServer_RunCallbacks',
    'SteamGameServer_Shutdown',
    'g_pSteamClientGameServer',
}

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--steam-api', required=True, type=Path, help='Local libsteam_api.dylib from your Steamworks SDK or installed game')
add_arch(parser)
args = parser.parse_args()
source = args.steam_api.expanduser().resolve()
if not source.is_file():
    parser.error(f'Missing Steam API runtime: {source}')
if subprocess.run(['lipo', '-verify_arch', args.arch, source]).returncode:
    parser.error(f'{source} must contain a {args.arch} slice')
exports = subprocess.check_output(['nm', '-arch', args.arch, '-gjU', source], text=True)
missing = REQUIRED_EXPORTS - {name.removeprefix('_') for name in exports.splitlines()}
if missing:
    parser.error(f'{source} is missing required Steamworks exports: {", ".join(sorted(missing))}')
root = Path(__file__).resolve().parent.parent
products = derived(args.arch) / 'Build/Products'
for directory in (root / 'lib/public/osx64', root.parent / 'game/bin', products / 'Debug', products / 'Release'):
    directory.mkdir(parents=True, exist_ok=True)
    destination = directory / 'libsteam_api.dylib'
    if destination.resolve() != source:
        shutil.copy2(source, destination)
    print(destination)
print(f'Source SHA256: {hashlib.sha256(source.read_bytes()).hexdigest()}')
