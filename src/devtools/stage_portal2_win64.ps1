param(
    [string]$SteamDir = "",
    [string]$StageDir = "",
    [switch]$BinariesOnly
)

$ErrorActionPreference = "Stop"
$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..\..")).Path
if (-not $StageDir) {
    $StageDir = Join-Path $RepoRoot "src\build\win64\portal2_runtime"
}

function Find-Portal2SteamDir {
    $candidates = @()
    $steamPath = (Get-ItemProperty -Path 'HKCU:\Software\Valve\Steam' -Name SteamPath -ErrorAction SilentlyContinue).SteamPath
    if ($steamPath) {
        $candidates += Join-Path $steamPath 'steamapps\common\Portal 2'
        $vdf = Join-Path $steamPath 'steamapps\libraryfolders.vdf'
        if (Test-Path $vdf) {
            Select-String -Path $vdf -Pattern '"path"\s+"([^"]+)"' | ForEach-Object {
                $p = $_.Matches[0].Groups[1].Value -replace '\\\\', '\'
                $candidates += Join-Path $p 'steamapps\common\Portal 2'
            }
        }
    }
    foreach ($c in ($candidates | Select-Object -Unique)) {
        if (Test-Path (Join-Path $c 'portal2\pak01_dir.vpk')) {
            return $c
        }
    }
    throw "Could not find a complete Steam Portal 2 installation (portal2\pak01_dir.vpk). Pass -SteamDir explicitly."
}

New-Item -ItemType Directory -Force -Path $StageDir, "$StageDir\bin", "$StageDir\bin\x64", "$StageDir\portal2\bin", "$StageDir\portal2\bin\x64" | Out-Null

if (-not $BinariesOnly) {
    if (-not $SteamDir) {
        $SteamDir = Find-Portal2SteamDir
    }
    if (-not (Test-Path (Join-Path $SteamDir 'portal2\pak01_dir.vpk'))) {
        throw "SteamDir does not contain portal2\pak01_dir.vpk: $SteamDir"
    }
    Write-Output "Copying Portal 2 Steam assets (read-only source): $SteamDir -> $StageDir"
    foreach ($dir in @("platform", "update", "portal2_dlc1", "portal2_dlc2")) {
        $srcSub = Join-Path $SteamDir $dir
        if (Test-Path $srcSub) {
            robocopy $srcSub (Join-Path $StageDir $dir) /E /MT:8 /R:1 /W:1 /NFL /NDL /NP /NJH | Out-Null
            if ($LASTEXITCODE -ge 8) { throw "robocopy failed for $dir ($LASTEXITCODE)" }
        }
    }
    robocopy (Join-Path $SteamDir "portal2") (Join-Path $StageDir "portal2") /E /MT:8 /R:1 /W:1 /XD (Join-Path $SteamDir "portal2\bin") (Join-Path $SteamDir "portal2\SAVE") /NFL /NDL /NP /NJH | Out-Null
    if ($LASTEXITCODE -ge 8) { throw "robocopy failed for portal2 ($LASTEXITCODE)" }

    Copy-Item (Join-Path $SteamDir "steam_appid.txt") (Join-Path $StageDir "steam_appid.txt") -Force
    Get-ChildItem (Join-Path $SteamDir "bin") -Filter "*.cfg" | Copy-Item -Destination "$StageDir\bin" -Force
    Get-ChildItem (Join-Path $SteamDir "bin") -Filter "*.cfg" | Copy-Item -Destination "$StageDir\bin\x64" -Force
    $vidCfg = Join-Path $SteamDir "bin\vidcfg.bin"
    if (Test-Path $vidCfg) {
        Copy-Item $vidCfg "$StageDir\bin\vidcfg.bin" -Force
        Copy-Item $vidCfg "$StageDir\bin\x64\vidcfg.bin" -Force
    }
}

# Keep bin\ and portal2\bin\ free of DLLs so Win64 strictly loads from bin\x64\ and portal2\bin\x64\.
Get-ChildItem "$StageDir\bin\*" -File -Include *.dll,*.pdb -ErrorAction SilentlyContinue | Remove-Item -Force
Get-ChildItem "$StageDir\portal2\bin\*" -File -Include *.dll,*.pdb -ErrorAction SilentlyContinue | Remove-Item -Force

$GameRoot = Join-Path $RepoRoot "game"
Copy-Item "$GameRoot\portal2_win64.exe" "$StageDir\portal2_win64.exe" -Force
Copy-Item "$GameRoot\portal2_win64.pdb" "$StageDir\portal2_win64.pdb" -Force
Copy-Item "$GameRoot\bin\x64\*.dll" "$StageDir\bin\x64\" -Force
Copy-Item "$GameRoot\bin\x64\*.pdb" "$StageDir\bin\x64\" -Force
Copy-Item "$GameRoot\portal2\bin\x64\*.dll" "$StageDir\portal2\bin\x64\" -Force
Copy-Item "$GameRoot\portal2\bin\x64\*.pdb" "$StageDir\portal2\bin\x64\" -Force

Write-Output "Staged Win64 binaries into $StageDir"
