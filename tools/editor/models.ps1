param(
    [ValidateSet('all','m21','infantry_models','ordnance','support_variants','weapon_boxes','pmc_skin','pmc_fabric','allied_skin','delta_helmet','infantry_meshes','population','crew_poses','weapon_sheets')]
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
    $action=if($Write){'write'}else{'verify'}
    if ($Mode -eq 'weapon_sheets') {
        & $Zig c++ -std=c++17 -O1 -ffp-contract=off -Wall (Join-Path $PSScriptRoot 'weapon_sheets.cpp') -municode -lshlwapi -lbcrypt -lgdiplus -lgdi32 -o $exe
        if($LASTEXITCODE){throw 'Weapon sheet build failed'}
        $dest = if ($Write) { 'docs/research/weapons' } else { $temp }
        & $exe $Basis $GameDir $dest
        if($LASTEXITCODE){throw 'Weapon sheet render failed'}
    } elseif ($Mode -notin 'population','crew_poses','pmc_fabric') {
        & $Zig c++ -std=c++17 -O1 -ffp-contract=off -Wall (Join-Path $PSScriptRoot 'models.cpp') -municode -lshlwapi -lbcrypt -o $exe
        if($LASTEXITCODE){throw 'Model build failed'}
        & $exe $Mode.ToLowerInvariant() $Basis $GameDir $action
        if($LASTEXITCODE){throw "Model check failed ($Mode)"}
    }
    if ($Mode -in 'all','pmc_fabric') {
        $fabric=Join-Path $temp 'pmc_fabric.exe'
        & $Zig c++ -std=c++17 -O1 -ffp-contract=off -Wall (Join-Path $PSScriptRoot 'pmc_fabric.cpp') -municode -lshlwapi -lbcrypt -lgdiplus -lgdi32 -o $fabric
        if($LASTEXITCODE){throw 'PMC fabric build failed'}
        & $fabric $action $Basis $GameDir $temp
        if($LASTEXITCODE){throw 'PMC fabric check failed'}
    }
    if ($Mode -in 'all','population','crew_poses') {
        $people=Join-Path $temp 'population.exe'
        & $Zig c++ -std=c++17 -O1 -ffp-contract=off -Wall (Join-Path $PSScriptRoot 'population.cpp') -municode -lshlwapi -lbcrypt -lgdiplus -lgdi32 -o $people
        if($LASTEXITCODE){throw 'Population build failed'}
        if ($Mode -ne 'crew_poses') {
            & $people $action $Basis $GameDir
            if($LASTEXITCODE){throw 'Population check failed'}
        }
        if ($Mode -ne 'population') {
            & $people crew_poses $Basis $GameDir
            if($LASTEXITCODE){throw 'Crew poses failed'}
        }
    }
} finally {
    Pop-Location
    $sources=Join-Path $temp 'textures\people'
    if(Test-Path -LiteralPath $sources){
        Get-ChildItem -LiteralPath $sources -File -Filter 'wto_pmc_*.dds' | Remove-Item
        [IO.Directory]::Delete($sources)
        [IO.Directory]::Delete((Join-Path $temp 'textures'))
    }
    Get-ChildItem -LiteralPath $temp -File | Remove-Item
    [IO.Directory]::Delete($temp)
}
