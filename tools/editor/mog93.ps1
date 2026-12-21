param(
    [ValidateSet('Test','Build')][string]$Mode='Test',
    [string]$Zig='D:\Games\_wto_tools\zig14\ziglang\zig.exe',
    [string]$Root=(Join-Path $PSScriptRoot '..\..'),
    [string]$Base='D:\Games\Warfare\basis',
    [string]$OutputRoot,
    [switch]$Write
)
$ErrorActionPreference='Stop'
if ($Mode -eq 'Test' -and ($Write -or $OutputRoot)) { throw 'Use -Mode Build for map generation' }
$Root=(Resolve-Path -LiteralPath $Root).Path
$arguments=@($Root)
$source=Join-Path $PSScriptRoot '..\tests\mog93.cpp'
if ($Mode -eq 'Build') {
    $source=Join-Path $PSScriptRoot 'mog93.cpp'
    if (!$OutputRoot) { $OutputRoot=$Root }
    $arguments+=@((Resolve-Path -LiteralPath $Base).Path,$OutputRoot)
    if ($Write) { $arguments+='--write' }
}
$temp=Join-Path $env:TEMP ('wto-mog93-'+[guid]::NewGuid().ToString('N'))
[void][IO.Directory]::CreateDirectory($temp)
$exe=Join-Path $temp 'mog93.exe'
try {
    & $Zig c++ -std=c++17 -O1 -ffp-contract=off -Wno-unqualified-std-cast-call -municode $source -lxmllite -lshlwapi -o $exe
    if($LASTEXITCODE){throw 'Mog93 build failed'}
    & $exe @arguments
    if($LASTEXITCODE){throw 'Mog93 checks failed'}
} finally {
    Get-ChildItem -LiteralPath $temp -File | Remove-Item
    [IO.Directory]::Delete($temp)
}
