#requires -Version 5.1
# Compare the Delta skins with the original MLMS files. No game process required.
param(
    [string]$GameDir = 'D:\Games\Warfare',
    [string]$Root = (Join-Path $PSScriptRoot '..\..\basis')
)
$ErrorActionPreference = 'Stop'
$encoding = [Text.Encoding]::GetEncoding(28591) # reversible one-byte mapping
$skinPath = 'animations\new\skin'

function Get-MeshArray([byte[]]$data, [string]$tag, [int]$stride) {
    $text = $encoding.GetString($data)
    foreach ($chunk in [regex]::Matches($text, "(?s)$tag....VLAR")) {
        $i = $chunk.Index
        if ([BitConverter]::ToInt32($data,$i+4) -ne ($i+8)) { continue }
        $n = [BitConverter]::ToInt32($data,$i+12)
        if ($n -lt 1 -or $i+16+$stride*$n -gt $data.Length) { throw "Invalid $tag size" }
        return @{Offset=$i+16; Count=$n}
    }
    throw "Missing $tag chunk"
}

foreach ($number in '01','02','03','04') {
    $masked = $number -in '02','03'
    $texture = if ($masked) { 'wt_delta_02_high' } else { 'wt_delta_01_high' }
    foreach ($suffix in '','_lod1') {
        $name = "delta_$number$suffix.mld"
        $original = [IO.File]::ReadAllBytes((Join-Path $GameDir "basis\$skinPath\us_$name"))
        $current = [IO.File]::ReadAllBytes((Join-Path $Root "$skinPath\wt_$name"))
        $pos = Get-MeshArray $original POST 12
        $uv = Get-MeshArray $original UV00 8
        $newUV = Get-MeshArray $current UV00 8
        if ($pos.Count -ne $uv.Count -or $newUV.Count -lt $uv.Count) {
            throw "$name has unexpected mesh dimensions"
        }

        $expected = $encoding.GetString($original).Replace('us_delta_01_high.tga',"$texture.tga").Replace('us_delta_01_','wt_delta_01_')
        if ($suffix) {
            $normalized = $current.Clone()
            [Array]::Copy($original,$uv.Offset,$normalized,$uv.Offset,8*$uv.Count)
            if (!$encoding.GetString($normalized).Equals($expected)) { throw "$name changed outside UV00 and asset IDs" }
        } else {
            # Near meshes append equipment. Check the original geometry and skinning
            # at their relocated offsets, then compare the original UV range below.
            $arrays = @{ POST=12; INDX=2; VNRM=12; IDNT=4; MTID=2; BONS=1; BNWT=4; LBOM=64 }
            foreach ($tag in $arrays.Keys) {
                $stride = $arrays[$tag]
                $before = Get-MeshArray $original $tag $stride
                $after = Get-MeshArray $current $tag $stride
                $length = $before.Count * $stride
                if ($after.Count -lt $before.Count -or
                    !$encoding.GetString($current,$after.Offset,$length).Equals($encoding.GetString($original,$before.Offset,$length))) {
                    throw "$name original $tag changed"
                }
            }
        }

        # Coordinates in units of the original 256x256 atlas. Mirrored face
        # vertices share UVs. Some cheek/temple points differ in the source.
        $left = @()
        $right = @()
        $count = 0
        $maxU = $maxV = 0.0
        for ($i=0; $i -lt $uv.Count; $i++) {
            $p = $pos.Offset + 12*$i
            $t = $uv.Offset + 8*$i
            $z = [BitConverter]::ToSingle($original,$p+8)
            $u = 256 * [double][BitConverter]::ToSingle($original,$t)
            $v = 256 * [double][BitConverter]::ToSingle($original,$t+4)
            $key = [BitConverter]::ToInt64($original,$t)
            $newT = $newUV.Offset + 8*$i
            $value = [BitConverter]::ToInt64($current,$newT)
            $face = $z -gt 1.5 -and $u -gt 42 -and $u -lt 83 -and $v -ge 0 -and $v -lt 60
            if ($face -ne ($key -ne $value)) { throw "$name vertex $i unexpected UV change or uncorrected face" }
            if (!$face) { continue }
            $count++
            $newU = 256 * [double][BitConverter]::ToSingle($current,$newT)
            $newV = 256 * [double][BitConverter]::ToSingle($current,$newT+4)
            if (!($newU -gt $u -and $newU -lt 81 -and $newU-$u -lt 5.3 -and
                  $newV -gt $v -and $newV -lt 57 -and $newV-$v -lt 4.1)) {
                throw "$name vertex $i outside the corrected face region"
            }
            $maxU = [Math]::Max($maxU,($newU-$u))
            $maxV = [Math]::Max($maxV,($newV-$v))
            $x = [BitConverter]::ToSingle($original,$p)
            $point = @{U=$u; V=$v; DU=$newU-$u; DV=$newV-$v}
            if ($x -lt -0.003) { $left += $point }
            if ($x -gt 0.003) { $right += $point }
        }
        $pairs = 0
        foreach ($a in $left) {
            foreach ($b in $right) {
                if ([Math]::Abs($a.U-$b.U) -ge 0.2 -or [Math]::Abs($a.V-$b.V) -ge 0.2) { continue }
                if ([Math]::Abs($a.DU-$b.DU) -gt 0.04 -or [Math]::Abs($a.DV-$b.DV) -gt 0.04) {
                    throw "$name asymmetric UV pair"
                }
                $pairs++
            }
        }
        # Peak displacements of the reviewed face and mask mappings, in atlas pixels.
        if ($suffix) {
            $expectedCount, $expectedPairs = 16, 5
            $expectedU, $expectedV = if ($masked) { 3.32, 2.82 } else { 4.14, 3.76 }
        } else {
            $expectedCount, $expectedPairs = 42, 16
            $expectedU, $expectedV = if ($masked) { 4.27, 3.0 } else { 5.19, 4.0 }
        }
        if ($count -ne $expectedCount -or $pairs -ne $expectedPairs -or
            [Math]::Abs($maxV-$expectedV) -gt 0.01 -or [Math]::Abs($maxU-$expectedU) -gt 0.01) {
            throw "$name unexpected correction: $count vertices, $pairs pairs, peak offset $maxU / $maxV"
        }
    }
}
Write-Host 'Delta UV OK: 8 meshes, 232 face vertices, 84 mirrored pairs. Original geometry preserved.'
