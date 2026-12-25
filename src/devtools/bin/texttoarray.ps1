param(
    [Parameter(Mandatory = $true)][string]$InputPath,
    [Parameter(Mandatory = $true)][string]$SymbolName,
    [Parameter(Mandatory = $true)][string]$OutputPath
)

$bytes = [System.IO.File]::ReadAllBytes($InputPath)
$sb = New-Object System.Text.StringBuilder ($bytes.Length * 6 + 64)
[void]$sb.AppendFormat("static unsigned char {0}[] = {{{1}    ", $SymbolName, "`n")
for ($i = 0; $i -lt $bytes.Length; $i++) {
    [void]$sb.AppendFormat("0x{0:x2},", $bytes[$i])
    if (($i % 20) -eq 19) {
        [void]$sb.Append("`n    ")
    }
}
[void]$sb.Append("0x00`n};`n")
[System.IO.File]::WriteAllText($OutputPath, $sb.ToString(), (New-Object System.Text.ASCIIEncoding))
