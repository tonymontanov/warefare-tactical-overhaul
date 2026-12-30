param(
    [ValidateSet('All','Briefing','Relief')][string]$Mode='All',
    [string]$Root=(Join-Path $PSScriptRoot '..\..'),
    [string]$Terrain='basis/mog93.land.vt',
    [string]$Zig='D:\Games\_wto_tools\zig14\ziglang\zig.exe',
    [switch]$Write
)
$ErrorActionPreference='Stop'
$temp=Join-Path $env:TEMP ('wto-art-'+[guid]::NewGuid().ToString('N'))
[void][IO.Directory]::CreateDirectory($temp)
$exe=Join-Path $temp 'art.exe'
try {
    & $Zig c++ -std=c++17 -municode -O1 -ffp-contract=off -Wno-unqualified-std-cast-call (Join-Path $PSScriptRoot 'mog93_art.cpp') -lcrypt32 -lxmllite -lshlwapi -lgdiplus -lgdi32 -o $exe
    if($LASTEXITCODE){throw 'Map rendering build failed'}
    $action=if($Write){'write'}else{'verify'}
    & $exe (Join-Path $PSScriptRoot 'mog93_labels.bin') (Resolve-Path -LiteralPath $Root).Path $Terrain $Mode $action
    if($LASTEXITCODE){throw 'Map rendering failed'}
} finally {
    Get-ChildItem -LiteralPath $temp -File | Remove-Item
    [IO.Directory]::Delete($temp)
}
