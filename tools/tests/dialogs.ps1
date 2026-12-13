#requires -Version 5.1
param([string]$Root = (Join-Path $PSScriptRoot '..\..\basis'))
$ErrorActionPreference = 'Stop'
$doc = [xml]::new()
$doc.XmlResolver = $null
$doc.Load((Join-Path $Root 'locale\dialogs.xml'))
# Keep the original dialogue windows, including cutscene timing.
$seconds = @{
    wto_intro_mines=6; wto_n2_heli_assault=7; wto_n2_btr_columns=7
    wto_n2_blockade=8; wto_n2_bmp_block=7; wto_airport_air1=6; wto_airport_air2=6
    wto_3c2_brdm_fuel1=7; wto_3c2_brdm_fuel2=7; wto_3c2_btr_fuel1=7; wto_3c2_btr_fuel2=7
}
foreach ($cell in $doc.GetElementsByTagName('Data')) {
    if ($cell.InnerText -notmatch '^dialogs\\Mission_\w+\\(wto_\w+)\.wav$') { continue }
    $name = $Matches[1]
    if (!$seconds.ContainsKey($name)) { continue }
    $bytes = [IO.File]::ReadAllBytes((Join-Path $Root "sounds\$($cell.InnerText)"))
    if ($bytes.Length -ne 44+44100*$seconds[$name] -or
        [Text.Encoding]::ASCII.GetString($bytes,0,4) -cne 'RIFF' -or
        [Text.Encoding]::ASCII.GetString($bytes,8,8) -cne 'WAVEfmt ' -or
        [BitConverter]::ToUInt16($bytes,20) -ne 1 -or [BitConverter]::ToUInt16($bytes,22) -ne 1 -or
        [BitConverter]::ToUInt32($bytes,24) -ne 22050 -or [BitConverter]::ToUInt16($bytes,34) -ne 16 -or
        [Text.Encoding]::ASCII.GetString($bytes,36,4) -cne 'data' -or
        [BitConverter]::ToUInt32($bytes,40) -ne $bytes.Length-44) { throw "Unexpected WAV structure: $name" }
    $active = 0
    for ($i=44; $i -lt $bytes.Length; $i+=100) {
        if ([Math]::Abs([int][BitConverter]::ToInt16($bytes,$i)) -gt 300) { $active++ }
    }
    if ($active -lt $seconds[$name]*50) { throw "Dialog nearly silent: $name" }
    $seconds.Remove($name)
}
if ($seconds.Count) { throw "Missing dialog references: $($seconds.Keys)" }
Write-Host 'Dialog audio OK: 11 non-silent PCM files with original timings'
