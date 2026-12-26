param(
    [string]$Zig='D:\Games\_wto_tools\zig14\ziglang\zig.exe',
    [string]$Root=(Join-Path $PSScriptRoot '..\..'),
    [string]$Base='D:\Games\Warfare\basis',
    [string]$OutputRoot,
    [string]$Source,
    [string]$Rehearsal,
    [switch]$Write
)
$ErrorActionPreference='Stop'
$Root=(Resolve-Path -LiteralPath $Root).Path
if (!$OutputRoot) { $OutputRoot=$Root }
$arguments=@($Root,(Resolve-Path -LiteralPath $Base).Path,$OutputRoot)
if ($Write) { $arguments+='--write' }
if ($Rehearsal) { $arguments+=@('--rehearsal',$Rehearsal) }
if ($Source) { $arguments+=@('--source',(Resolve-Path -LiteralPath $Source).Path) }
$temp=Join-Path $env:TEMP ('wto-beng12-'+[guid]::NewGuid().ToString('N'))
[void][IO.Directory]::CreateDirectory($temp)
$exe=Join-Path $temp 'beng12.exe'
try {
    & $Zig c++ -std=c++17 -O1 -ffp-contract=off -Wno-unqualified-std-cast-call -municode (Join-Path $PSScriptRoot 'beng12.cpp') -lxmllite -lshlwapi -lole32 -lwindowscodecs -o $exe
    if($LASTEXITCODE){throw 'Beng12 build failed'}
    & $exe @arguments
    if($LASTEXITCODE){throw 'Beng12 checks failed'}
    $briefing=Join-Path $temp 'beng12_briefing.exe'
    & $Zig c++ -std=c++17 -O1 -Wno-unqualified-std-cast-call (Join-Path $PSScriptRoot 'beng12_briefing.cpp') -lgdiplus -o $briefing
    if($LASTEXITCODE){throw 'Beng12 briefing build failed'}
    Push-Location -LiteralPath $OutputRoot
    try {
        if($Write){
            [void][IO.Directory]::CreateDirectory((Join-Path (Get-Location).Path 'basis\textures\ui\pictures\BriefingMaps'))
            & $briefing --write
        }else{ & $briefing }
        if($LASTEXITCODE){throw 'Beng12 briefing checks failed'}
    } finally { Pop-Location }
} finally {
    for($attempt=0; $attempt -lt 10; $attempt++) {
        try {
            Get-ChildItem -LiteralPath $temp -File | Remove-Item
            break
        } catch {
            if($attempt -eq 9){throw}
            Start-Sleep -Milliseconds 250
        }
    }
    [IO.Directory]::Delete($temp)
}
