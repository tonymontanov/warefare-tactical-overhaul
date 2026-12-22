#requires -Version 5.1
# Test both the base used by dynamic squads and the fixed mission11a row.
param([string]$Root = (Join-Path $PSScriptRoot '..\..\basis'))
$ErrorActionPreference = 'Stop'
$doc = [xml]::new()
$doc.XmlResolver = $null
$doc.Load((Join-Path $Root 'scripts\species\humans.xml'))
$expected = @{
    us_delta_01_minimi = 'wt_delta_05'
    us_delta_01_m60 = 'wt_delta_05'
    us_delta_sniper_m24 = 'wt_delta_06'
    us_delta_01_minimi__v90__ginf_c4__rinf_m16__twto_inf_m16_opt__rinf_minimi_optics__twto_inf_minimi_optics_opt = 'wt_delta_05'
    us_delta_01_minimi__h110__v77__a110__rinf_m16__twto_inf_hk41_opt__rinf_minimi_optics__twto_inf_minimi_optics_opt = 'wt_delta_05'
}
foreach ($row in $doc.GetElementsByTagName('Row')) {
    $name = $row.Cell[0].InnerText
    if (!$name) { continue }
    if ($name -like 'look_*') { throw "Unexpected cosmetic donor $name" }
    $column = 0
    $mesh = ''
    foreach ($cell in $row.GetElementsByTagName('Cell')) {
        $column++
        if ($cell.HasAttribute('ss:Index')) { $column = [int]$cell.GetAttribute('ss:Index') }
        if ($column -eq 13) { $mesh = $cell.InnerText; break }
    }
    if ($expected.ContainsKey($name)) {
        if ($mesh -cne $expected[$name]) { throw "Missing helmet on $name" }
        $expected.Remove($name)
    } elseif ($mesh -in 'wt_delta_05','wt_delta_06') { throw "Unexpected helmet on $name" }
}
if ($expected.Count) { throw "Missing rows: $($expected.Keys)" }
# Follow the mesh directory like a loader. Scanning for individual chunks
# bypasses stale pointers and allowed the broken 0.46 meshes to pass.
$tags = 'POST','INDX','MTID','MPMR','MPM2','UV00','IDNT','VNRM','LCBN','LBOM','BONS','BNWT'
foreach ($number in '01','04','05','06') {
    foreach ($suffix in '','_lod1') {
        $file = "wt_delta_$number$suffix.mld"
        $data = [IO.File]::ReadAllBytes((Join-Path $Root "animations\new\skin\$file"))
        $ascii = [Text.Encoding]::ASCII
        $trlt = $ascii.GetString($data).IndexOf('TRLT',[StringComparison]::Ordinal)
        if ($trlt -lt 0) { throw "Missing TRLT in $file" }
        $dir = [BitConverter]::ToInt32($data,$trlt+16)
        if ($ascii.GetString($data,$dir,4) -cne 'RFAR' -or
            [BitConverter]::ToInt32($data,$dir+4) -ne $tags.Count -or
            $ascii.GetString($data,$dir+8,4) -cne 'MPEB') { throw "Invalid directory in $file" }
        for ($i=0; $i -lt $tags.Count; $i++) {
            $pos = [BitConverter]::ToInt32($data,$dir+12+4*$i)
            $tag = $tags[$i]
            $payload = if ($tag -eq 'LCBN') { 'RFAR' } else { 'VLAR' }
            if ($ascii.GetString($data,$pos,4) -cne $tag -or
                [BitConverter]::ToInt32($data,$pos+4) -ne $pos+8 -or
                $ascii.GetString($data,$pos+8,4) -cne $payload) {
                throw "Invalid $tag reference at $pos in $file"
            }
        }
    }
}
Write-Host 'Delta mesh directories OK: 8 meshes, 96 references'
Write-Host 'Delta helmets OK: base, mission11a, alternate and sniper'
