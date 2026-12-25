param([Parameter(Mandatory = $true)][string]$SteamApi)
$ErrorActionPreference = 'Stop'
$sourceRoot = Split-Path $PSScriptRoot -Parent
$dll = Get-Item -LiteralPath $SteamApi
if ($dll.Name -ne 'steam_api64.dll') { throw 'Expected an existing steam_api64.dll.' }
$bytes = [IO.File]::ReadAllBytes($dll.FullName)
$peOffset = [BitConverter]::ToInt32($bytes, 60)
if ([BitConverter]::ToUInt16($bytes, $peOffset + 4) -ne 0x8664) { throw 'Steam API must be AMD64.' }
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vsRoot = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vsRoot) { throw 'Visual Studio C++ Build Tools were not found.' }
$version = (Get-Content (Join-Path $vsRoot 'VC\Auxiliary\Build\Microsoft.VCToolsVersion.default.txt')).Trim()
$toolRoot = Join-Path $vsRoot "VC\Tools\MSVC\$version\bin\Hostx64\x64"
$exports = & (Join-Path $toolRoot 'dumpbin.exe') /exports $dll.FullName
if ($LASTEXITCODE) { throw 'Cannot inspect Steam API exports.' }
$names = @($exports | ForEach-Object {
    if ($_ -match '^\s+\d+\s+[0-9A-Fa-f]+\s+[0-9A-Fa-f]+\s+(\S+)') { $Matches[1] }
})
foreach ($required in @('SteamAPI_Init', 'SteamAPI_RunCallbacks', 'SteamAPI_GetSteamInstallPath', 'SteamClient')) {
    if ($required -notin $names) { throw "Steam API lacks legacy export: $required" }
}
$buildRoot = Join-Path $sourceRoot 'build\win64'
$libRoot = Join-Path $sourceRoot 'lib\public\x64'
$runtimeRoot = Join-Path $sourceRoot '..\game\bin\x64'
foreach ($directory in @($buildRoot, $libRoot, $runtimeRoot)) { New-Item -ItemType Directory -Force $directory | Out-Null }
$definition = Join-Path $buildRoot 'steam_api.def'
@('LIBRARY steam_api64.dll', 'EXPORTS') + $names | Set-Content -Encoding ASCII $definition
& (Join-Path $toolRoot 'lib.exe') /nologo /machine:x64 "/def:$definition" "/out:$(Join-Path $libRoot 'steam_api.lib')"
if ($LASTEXITCODE) { throw 'Steam API import library generation failed.' }
Copy-Item -LiteralPath $dll.FullName -Destination (Join-Path $runtimeRoot 'steam_api64.dll') -Force
Write-Host "Prepared local Steam API from $($dll.FullName). Runtime interface compatibility still requires testing."
