#requires -Version 5.1
param([string]$GameDir='D:\Games\Warfare',[string]$Tcc='D:\Games\_wto_tools\tcc\tcc.exe',[switch]$KeepSamples)
$ErrorActionPreference='Stop'
$root=(Get-Item (Join-Path $PSScriptRoot '..\..')).FullName
$temp=Join-Path ([IO.Path]::GetTempPath()) ('wto-badges-'+[guid]::NewGuid().ToString('N'))
$rel='basis\textures\ui\pictures\tech_pic'
$dst=Join-Path $temp $rel
$src=Join-Path $root 'tools\native\src'
New-Item -ItemType Directory -Path $dst -Force | Out-Null
Push-Location $temp
try {
    $icons=Join-Path $dst 'UnitTypeIcon'
    New-Item -ItemType Directory -Path $icons | Out-Null
    foreach($name in 'pwc','delta') {
        foreach($suffix in '','_preselected','_selected') {
            $file=Join-Path $GameDir "$rel\UnitTypeIcon\$name$suffix.tga"
            Copy-Item -LiteralPath $file -Destination $icons
            if ($name -eq 'pwc' -and $suffix -ne '_selected') {
                Copy-Item -LiteralPath $file -Destination "$icons\partial$suffix.tga"
            }
        }
    }
    & $Tcc -m32 -Wall -I $src -o 'test.exe' (Join-Path $PSScriptRoot 'badges.c') (Join-Path $src 'md5.c')
    if ($LASTEXITCODE) { throw 'TCC failed' }
    for ($i=0;$i -lt 2;$i++) {
        & .\test.exe
        if ($LASTEXITCODE) { throw 'Hover test failed' }
        if (@(Get-ChildItem -LiteralPath "$dst\wb1" -File).Count -ne 6) { throw 'Cache count' }
    }
    if ($KeepSamples) { Write-Host "Samples: $temp" }
} finally {
    Pop-Location
    if (!$KeepSamples -and (Resolve-Path -LiteralPath $temp).Path -eq $temp -and
        (Split-Path $temp -Leaf) -match '^wto-badges-[a-f0-9]{32}$') {
        Remove-Item -LiteralPath $temp -Recurse -Force
    }
}
