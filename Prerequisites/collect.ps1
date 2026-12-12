#requires -Version 5.1
# Copy only. Never run installers or replace different local files.
param([string]$GameDir = 'D:\Games\Warfare')
$ErrorActionPreference = 'Stop'
$support = Join-Path $GameDir 'Support'
$destination = Join-Path $PSScriptRoot 'local'
$names = @('PhysX\PhysX_8.04.25_SystemSoftware.exe','VCRedist\vcredist_x86.exe','VCRedist\vcredist_x64.exe','DirectX9\DXSETUP.exe')
foreach ($name in $names) {
    if (!(Test-Path -LiteralPath (Join-Path $support $name) -PathType Leaf)) { throw "Missing $name in $support" }
}
$names += Get-ChildItem -LiteralPath (Join-Path $support 'DirectX9') -File |
    Where-Object Name -ne 'DXSETUP.exe' | ForEach-Object { 'DirectX9\' + $_.Name }
$manifest = foreach ($name in ($names | Sort-Object)) {
    $src = Join-Path $support $name
    $dst = Join-Path $destination $name
    $hash = (Get-FileHash -LiteralPath $src -Algorithm SHA256).Hash
    if (!(Test-Path -LiteralPath $dst)) {
        New-Item -ItemType Directory -Force -Path (Split-Path -Parent $dst) | Out-Null
        [IO.File]::Copy($src,$dst,$false)
    }
    if ((Get-FileHash -LiteralPath $dst -Algorithm SHA256).Hash -ne $hash) { throw "Hash mismatch: $dst" }
    "$hash  $name"
}
[IO.File]::WriteAllLines((Join-Path $destination 'SHA256SUMS.txt'),[string[]]$manifest)
Write-Host "Verified $($manifest.Count) files in $destination"
