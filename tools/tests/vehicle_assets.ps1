#requires -Version 5.1
# Damage overlays are drawn directly on the vehicle portrait.
param([string]$Root = (Join-Path $PSScriptRoot '..\..\basis'))
$ErrorActionPreference = 'Stop'
$ui = Join-Path (Get-Item -LiteralPath $Root).FullName 'textures\ui\pictures'
function Get-ImageBounds([string]$Relative) {
    $bytes = [IO.File]::ReadAllBytes((Join-Path $ui "$Relative.tga"))
    if ($bytes.Length -lt (18+170*110*4) -or $bytes[0] -ne 0 -or $bytes[1] -ne 0 -or
        $bytes[2] -ne 2 -or [BitConverter]::ToUInt16($bytes,12) -ne 170 -or
        [BitConverter]::ToUInt16($bytes,14) -ne 110 -or $bytes[16] -ne 32 -or $bytes[17] -ne 8) {
        throw "Expected uncompressed bottom-left 170 x 110 RGBA TGA: $Relative"
    }
    $left = 170; $bottom = 110; $right = -1; $top = -1
    for ($y=0; $y -lt 110; $y++) {
        for ($x=0; $x -lt 170; $x++) {
            if ($bytes[21+4*($x+170*$y)] -eq 0) { continue }
            if ($x -lt $left) { $left = $x }
            if ($x -gt $right) { $right = $x }
            if ($y -lt $bottom) { $bottom = $y }
            if ($y -gt $top) { $top = $y }
        }
    }
    if ($right -lt 0) { throw "Fully transparent image: $Relative" }
    return "$left,$bottom,$right,$top"
}

$tracked = 'sw_tank_t55_base','sw_tank_t55a','sw_tank_t55mv','tank_paladin',
    'tank_us_challenger2','tank_us_leclerc','tank_us_warrior'
$cars = 'sw_car_toyota_40mm','sw_car_toyota_gun','sw_car_toyota_guntruck','sw_car_toyota_track'
$vehicles = $tracked + $cars + 'vertolet_uh1h' + 'vertolet_uh1v'
$count = 0
foreach ($id in $vehicles) {
    $null = Get-ImageBounds "tech_pic\$id"
    $layers = @('ekipazh')
    if ($id -in $tracked -or $id -in $cars) {
        $layers += 'engine','shassi'
        if ($id -ne 'sw_car_toyota_track') { $layers += 'gun' }
    }
    if ($id -in $tracked) {
        $layers += if ($id -eq 'tank_us_warrior') { 'gruz' } else { 'bash' }
    }
    foreach ($layer in $layers) {
        $base = "ots\${id}_$layer"
        $bounds = Get-ImageBounds $base
        foreach ($suffix in '_black','_red') {
            if ((Get-ImageBounds "$base$suffix") -ne $bounds) { throw "Shifted damage overlay: $base$suffix" }
        }
        $count += 3
    }
}
# The two Huey variants share the portrait and crew overlay.
foreach ($pattern in 'tech_pic\{0}','ots\{0}_ekipazh','ots\{0}_ekipazh_black','ots\{0}_ekipazh_red') {
    $hashes = foreach ($id in 'vertolet_uh1h','vertolet_uh1v') {
        (Get-FileHash -LiteralPath (Join-Path $ui (($pattern -f $id)+'.tga'))).Hash
    }
    if ($hashes[0] -ne $hashes[1]) { throw "Check Huey portrait and overlay alignment: $pattern" }
}
Write-Host "Vehicle graphics OK: $($vehicles.Count) portraits, $count damage overlays"
