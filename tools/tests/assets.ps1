#requires -Version 5.1
# Offline checks for the December skin and shop assets. Never opens the game.
param([string]$Root = (Join-Path $PSScriptRoot '..\..\basis'))
$ErrorActionPreference = 'Stop'
$Root = (Get-Item -LiteralPath $Root).FullName
function Read-AssetXml($relative) {
    $doc = [Xml.XmlDocument]::new()
    $doc.XmlResolver = $null
    $doc.Load((Join-Path $Root $relative))
    return $doc
}
function Test-Card($relative) {
    $b = [IO.File]::ReadAllBytes((Join-Path $Root "textures\ui\pictures\$relative.tga"))
    if ($b.Length -lt (18 + $b[0] + 170*110*4) -or $b[1] -ne 0 -or $b[2] -ne 2 -or
        [BitConverter]::ToUInt16($b,12) -ne 170 -or [BitConverter]::ToUInt16($b,14) -ne 110 -or $b[16] -ne 32) {
        throw "Invalid 170 x 110 RGBA TGA: $relative"
    }
}

$humans = Read-AssetXml 'scripts\species\humans.xml'
$used = @{}
foreach ($row in $humans.GetElementsByTagName('Row')) {
    $column = 0
    foreach ($cell in $row.GetElementsByTagName('Cell')) {
        $column++
        if ($cell.HasAttribute('ss:Index')) { $column = [int]$cell.GetAttribute('ss:Index') }
        if ($column -eq 13 -and $cell.InnerText -match '^wt_(delta|rangers)_') { $used[$cell.InnerText] = $true }
    }
}
# Delta 05 and 06 share the materials of 04 and 01 at both distances.
$skins = @{
    wt_delta_01   = 'wt_delta_01_high',   'wt_delta_01_barret', 202148,31705
    wt_delta_02   = 'wt_delta_02_high',   'wt_delta_01_m16',    198869,29382
    wt_delta_03   = 'wt_delta_02_high',   'wt_delta_01_minimi', 200856,30857
    wt_delta_04   = 'wt_delta_01_high',   'wt_delta_01_gl',     190232,28757
    wt_delta_05   = 'wt_delta_01_high',   'wt_delta_01_gl',     210584,35989
    wt_delta_06   = 'wt_delta_01_high',   'wt_delta_01_barret', 222500,38937
    wt_rangers_01 = 'wt_rangers_01_high', 'wt_rangers_01_gl',   181368,31041
    wt_rangers_02 = 'wt_rangers_01_high', 'wt_rangers_01_m4',   168944,27985
    wt_rangers_03 = 'wt_rangers_01_high', 'wt_rangers_01_m24',  186553,33986
}
if (Compare-Object @($skins.Keys) @($used.Keys)) { throw 'Unexpected or unused Delta / Ranger skin IDs in humans.xml' }
$textures = @{}
foreach ($skin in $skins.Keys) {
    $texture, $material, $mainSize, $lodSize = $skins[$skin]
    $textures[$texture] = $true
    foreach ($suffix in '', '_lod1') {
        $id = $material + $suffix
        $file = "$skin$suffix.mld"
        $b = [IO.File]::ReadAllBytes((Join-Path $Root "animations\new\skin\$file"))
        $text = [Text.Encoding]::ASCII.GetString($b)
        $expected = if ($suffix) { $lodSize } else { $mainSize }
        if ($b.Length -ne $expected -or $text -cnotmatch "\b$id\b" -or !$text.Contains("$texture.tga")) {
            throw "MLD size, material or texture mismatch: $file"
        }
        $mats = [IO.File]::ReadAllText((Join-Path $Root "materials\skin\$id.mats"))
        if ($mats -cnotmatch "(?m)^\s*Texture\s*=\s*people/$texture\s*$") { throw "Wrong material: $id" }
        if (!(Get-Item -LiteralPath (Join-Path $Root "scripts\lboxes\$id.lbox")).Length) { throw "Empty lbox: $id" }
    }
}
foreach ($texture in $textures.Keys) {
    $b = [IO.File]::ReadAllBytes((Join-Path $Root "textures\people\$texture.dds"))
    # 512 x 512 DXT1, 10 levels down to 1 x 1, each level has at least one 8-byte block.
    if ($b.Length -ne 174904 -or [Text.Encoding]::ASCII.GetString($b,0,4) -cne 'DDS ' -or
        [BitConverter]::ToInt32($b,4) -ne 124 -or [BitConverter]::ToInt32($b,12) -ne 512 -or
        [BitConverter]::ToInt32($b,16) -ne 512 -or [BitConverter]::ToInt32($b,28) -ne 10 -or
        [Text.Encoding]::ASCII.GetString($b,84,4) -cne 'DXT1') { throw "Invalid DDS: $texture" }
}
$cards = @{
    tanks = 'tank_us_challenger2','tank_us_leclerc','tank_us_warrior'
    cars = 'hawker800','car_ural_trailer'
    squads = 'us_delta_sniper_01','saudi_coucil',
        'ar_black_said',
        'ar_btr_crew_01',
        'ar_commando_01',
        'ar_heli_crew_01',
        'ar_infantry_01',
        'ar_infantry_heavy_01',
        'ar_infantry_light_01',
        'ar_infantry_medium_01',
        'ar_infantry_pk',
        'ar_infantry_rpg_squad_01',
        'ar_infantry_small_01',
        'ar_merc_pzrk_squad_01',
        'ar_mercenary_01',
        'ar_mojahed_01',
        'ar_mojahed_pk',
        'ar_mojahed_pzrk_squad_01',
        'ar_mojahed_rpg_squad_01',
        'ar_mojahed_sniper',
        'ar_mortar_team_01',
        'ar_sniper_squad_01',
        'ar_tank_crew_01'
    helicopters = 'vertolet_uh1v'
}
foreach ($kind in $cards.Keys) {
    $locale = Read-AssetXml "locale\$kind.xml"
    $species = Read-AssetXml "scripts\species\$kind.xml"
    foreach ($id in $cards[$kind]) {
        $query = "//*[local-name()='Row'][*[local-name()='Cell'][1]='$id']"
        $names = $locale.SelectNodes($query)
        if ($species.SelectNodes($query).Count -ne 1 -or $names.Count -ne 1 -or
            [string]::IsNullOrWhiteSpace($names[0].Cell[1].InnerText)) { throw "Missing or duplicate unit / name: $id" }
        Test-Card "tech_pic\$id"
        if ($kind -eq 'tanks') {
            $extra = if ($id -eq 'tank_us_warrior') { 'gruz' } else { 'bash' }
            foreach ($part in 'engine','ekipazh','gun','shassi',$extra) {
                foreach ($state in '','_black','_red') { Test-Card "ots\${id}_$part$state" }
            }
        }
    }
}
# Contours in ots must use the same projection as the portrait under them.
$ui = Join-Path $Root 'textures\ui\pictures'
$parts = @('tech_pic\{0}')
foreach ($part in 'bash','engine','ekipazh','gun','shassi') {
    foreach ($state in '','_black','_red') { $parts += "ots\{0}_$part$state" }
}
foreach ($pattern in $parts) {
    $reference = Join-Path $ui (($pattern -f 'sw_tank_t55_base') + '.tga')
    Test-Card ($pattern -f 'sw_tank_t55_base')
    $expected = (Get-FileHash -LiteralPath $reference).Hash
    foreach ($id in 'sw_tank_t55a','sw_tank_t55mv') {
        $path = Join-Path $ui (($pattern -f $id) + '.tga')
        if ((Get-FileHash -LiteralPath $path).Hash -ne $expected) {
            throw "Check T-55 portrait and damage overlay alignment: $path"
        }
    }
}
Write-Host 'Assets OK: 18 models, 14 materials, 14 lboxes, 3 DDS, 29 localized units, 74 TGA plus 48 T-55 textures'
