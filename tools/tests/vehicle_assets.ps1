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
    'tank_us_challenger2','tank_us_leclerc','tank_us_warrior','tank_us_warrior_ptur'
$cars = 'sw_car_toyota_40mm','sw_car_toyota_gun','sw_car_toyota_guntruck','sw_car_toyota_track'
$cars += 'car_landrover110','car_btr60','car_condor','car_hummer_woodland','car_hummer_m134','car_hummer_m134_arm','car_hummer_m134_arm2',
    'tank_m113_m134','tank_m113_m134_arm','tank_m113_m134_arm2'
$vehicles = $tracked + $cars + 'vertolet_uh1h' + 'vertolet_uh1v' +
    'vertolet_kiowa_sdmr','vertolet_kiowa_m249','vertolet_huey_m61','vertolet_huey_m40',
    'vertolet_oh6_base','vertolet_oh6_mg','vertolet_oh6_nurs'
$count = 0
foreach ($id in $vehicles) {
    $null = Get-ImageBounds "tech_pic\$id"
    $layers = @('ekipazh')
    if ($id -in $tracked -or $id -in $cars) {
        $layers += 'engine','shassi'
        if ($id -ne 'sw_car_toyota_track') { $layers += 'gun' }
    }
    if ($id -in $tracked) {
        $layers += if ($id -in 'tank_us_warrior','tank_us_warrior_ptur') { 'gruz' } else { 'bash' }
    }
    if ($id -in 'car_btr60','car_condor' -or $id -like 'tank_m113_m134*') { $layers += 'gruz' }
    $renderedTank = $id -in 'sw_tank_t55a','sw_tank_t55mv','car_condor'
    if ($renderedTank) {
        $portrait = [IO.File]::ReadAllBytes((Join-Path $ui "tech_pic\$id.tga"))
        $covered = [bool[]]::new(170*110)
    }
    foreach ($layer in $layers) {
        $base = "ots\${id}_$layer"
        $bounds = Get-ImageBounds $base
        foreach ($suffix in '_black','_red') {
            if ((Get-ImageBounds "$base$suffix") -ne $bounds) { throw "Shifted damage overlay: $base$suffix" }
        }
        if ($renderedTank) {
            $mask = [IO.File]::ReadAllBytes((Join-Path $ui "$base.tga"))
            $black = [IO.File]::ReadAllBytes((Join-Path $ui "${base}_black.tga"))
            $red = [IO.File]::ReadAllBytes((Join-Path $ui "${base}_red.tga"))
            for ($i=0; $i -lt $covered.Length; $i++) {
                $alpha = 21+4*$i
                if ($mask[$alpha] -ne $black[$alpha] -or $mask[$alpha] -ne $red[$alpha]) {
                    throw "Mismatched damage states: $base pixel $i"
                }
                if (!$mask[$alpha]) { continue }
                if ($covered[$i] -or $portrait[$alpha] -lt 65) { throw "Misaligned tank module: $base pixel $i" }
                $covered[$i] = $true
            }
        }
        $count += 3
    }
    if ($renderedTank) {
        for ($i=0; $i -lt $covered.Length; $i++) {
            if ($portrait[21+4*$i] -gt 128 -and !$covered[$i]) { throw "Uncovered tank pixel: $id pixel $i" }
        }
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
