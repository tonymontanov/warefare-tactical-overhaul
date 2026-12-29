#requires -Version 5.1
param([string]$Root = (Join-Path $PSScriptRoot '..\..\basis'))
$ErrorActionPreference = 'Stop'
$doc = [xml]::new()
$doc.XmlResolver = $null
$doc.Load((Join-Path $Root 'locale\dialogs.xml'))
# Keep the original dialogue windows, including cutscene timing.
# Frame counts at 22050 Hz. The engine uses WAV length to time subtitles.
$frames = @{
    wto_3c2_brdm_fuel1=154350
    wto_3c2_brdm_fuel2=154350
    wto_3c2_btr_fuel1=154350
    wto_3c2_btr_fuel2=154350
    wto_airport_air1=132300
    wto_airport_air2=132300
    wto_intro_mines=132300
    wto_intro_mortars=132300
    mog93_down1=128402
    mog93_down2=207381
    mog93_down3=141672
    mog93_end1=59343
    mog93_end2=93162
    mog93_end3=171990
    mog93_irene1=22371
    mog93_landing1=124205
    mog93_landing2=122929
    mog93_raid1=133127
    mog93_raid2=127642
    mog93_rescue1=86926
    mog93_rescue2=104462
    mog93_second1=159587
    mog93_second2=58450
    mog93_second3=145719
    wto_n2_blockade=176400
    wto_n2_bmp_block=154350
    wto_n2_btr_columns=154350
    wto_n2_heli_assault=154350
}
foreach ($cell in $doc.GetElementsByTagName('Data')) {
    if ($cell.InnerText -notmatch '^dialogs\\Mission_\w+\\((?:wto|mog93)_\w+)\.wav$') { continue }
    $name = $Matches[1]
    if (!$frames.ContainsKey($name)) { continue }
    $bytes = [IO.File]::ReadAllBytes((Join-Path $Root "sounds\$($cell.InnerText)"))
    if ($bytes.Length -ne 44+2*$frames[$name] -or
        [Text.Encoding]::ASCII.GetString($bytes,0,4) -cne 'RIFF' -or
        [Text.Encoding]::ASCII.GetString($bytes,8,8) -cne 'WAVEfmt ' -or
        [BitConverter]::ToUInt16($bytes,20) -ne 1 -or [BitConverter]::ToUInt16($bytes,22) -ne 1 -or
        [BitConverter]::ToUInt32($bytes,24) -ne 22050 -or [BitConverter]::ToUInt16($bytes,34) -ne 16 -or
        [Text.Encoding]::ASCII.GetString($bytes,36,4) -cne 'data' -or
        [BitConverter]::ToUInt32($bytes,40) -ne $bytes.Length-44) { throw "Unexpected WAV structure: $name" }
    # Any nonzero PCM byte produces a character other than NUL.
    if ([Text.Encoding]::ASCII.GetString($bytes,44,$bytes.Length-44).Trim([char]0).Length) {
        throw "Expected a silent subtitle track: $name"
    }
    $frames.Remove($name)
}
if ($frames.Count) { throw "Missing dialog references: $($frames.Keys)" }
Write-Host 'Dialog audio OK: 27 silent PCM files with original timings'
