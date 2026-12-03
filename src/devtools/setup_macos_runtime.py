#!/usr/bin/env python3
"""Stage a local Steamworks runtime for Intel builds without tracking the binary."""
import argparse
import hashlib
from pathlib import Path
import shutil
import subprocess

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--steam-api', required=True, type=Path, help='Local libsteam_api.dylib from your Steamworks SDK or installed game')
args = parser.parse_args()
source = args.steam_api.expanduser().resolve()
if not source.is_file():
    parser.error(f'Missing Steam API runtime: {source}')
subprocess.run(['lipo', '-verify_arch', 'x86_64', str(source)], check=True)
exports = subprocess.check_output(['nm', '-arch', 'x86_64', '-gU', str(source)], text=True)
for symbol in ('SteamAPI_Init', 'SteamAPI_Shutdown', 'SteamAPI_RunCallbacks', 'SteamAPI_GetHSteamUser', 'SteamAPI_GetHSteamPipe'):
    if f' _{symbol}\n' not in exports:
        parser.error(f'{source} does not export the required legacy API: {symbol}')
root = Path(__file__).resolve().parent.parent
for directory in (root / 'lib/public/osx64', root.parent / 'game/bin', root / 'build/xcode-intel/Build/Products/Debug', root / 'build/xcode-intel/Build/Products/Release'):
    directory.mkdir(parents=True, exist_ok=True)
    destination = directory / 'libsteam_api.dylib'
    if destination.resolve() != source:
        shutil.copy2(source, destination)
    print(destination)
print(f'Source SHA256: {hashlib.sha256(source.read_bytes()).hexdigest()}')
