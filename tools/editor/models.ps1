param(
    [ValidateSet('all','m21','infantry_models','pmc_skin','allied_skin','delta_helmet','infantry_meshes')]
    [string]$Mode='all',
    [string]$Basis=(Join-Path $PSScriptRoot '..\..\basis'),
    [string]$GameDir='D:\Games\Warfare',
    [string]$Zig='D:\Games\_wto_tools\zig14\ziglang\zig.exe',
    [switch]$Write
)
$ErrorActionPreference='Stop'
$Basis=$ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Basis)
$GameDir=$ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($GameDir)
$temp=Join-Path $env:TEMP ('wto-models-'+[guid]::NewGuid().ToString('N'))
[void][IO.Directory]::CreateDirectory($temp)
$exe=Join-Path $temp 'models.exe'
Push-Location -LiteralPath (Join-Path $PSScriptRoot '..\..')
try {
    & $Zig c++ -std=c++17 -O1 -ffp-contract=off -Wall (Join-Path $PSScriptRoot 'models.cpp') -municode -lshlwapi -lbcrypt -o $exe
    if($LASTEXITCODE){throw 'Model build failed'}
    $action=if($Write){'write'}else{'verify'}
    & $exe $Mode.ToLowerInvariant() $Basis $GameDir $action
    if($LASTEXITCODE){throw "Model check failed ($Mode)"}
} finally {
    Pop-Location
    Get-ChildItem -LiteralPath $temp -File | Remove-Item
    [IO.Directory]::Delete($temp)
}
