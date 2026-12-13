#requires -Version 5.1
param([string]$GameDir='D:\Games\Warfare')
$ErrorActionPreference='Stop'
$root=Join-Path $PSScriptRoot '..\..\basis'
$sounds=Join-Path $GameDir 'basis\sounds'
if (!(Test-Path -LiteralPath $sounds -PathType Container)) { throw "No game sounds in $GameDir" }
$doc=[xml]::new()
$doc.XmlResolver=$null
$doc.Load((Join-Path $root 'scripts\species\voices.xml'))
# Resolve sparse SpreadsheetML columns in the header as well as each data row.
function Get-VoiceRows([xml]$Table) {
    $header = $null
    foreach ($row in $Table.GetElementsByTagName('Row')) {
        $col = 0
        $record = @{}
        foreach ($cell in $row.GetElementsByTagName('Cell')) {
            $col++
            if ($cell.HasAttribute('ss:Index')) { $col = [int]$cell.GetAttribute('ss:Index') }
            if (!$header) { $record[$col] = $cell.InnerText.Trim() }
            elseif ($header[$col] -in 'sysname','voices','ack_salute','ack_move') {
                $record[$header[$col]] = $cell.InnerText.Trim()
            }
        }
        if (!$header) { $header=$record; continue }
        if ($record.sysname -and $record.sysname -notmatch '^#') { $record }
    }
}
$profiles = @{}
foreach ($profile in Get-VoiceRows $doc) { $profiles[$profile.sysname] = $profile }
$links = 0
$repaired = @('tank_brem88','car_landrover110','vertolet_uh1v')
foreach ($name in 'humans','squads','cars','tanks','helicopters') {
    $units = [xml]::new()
    $units.XmlResolver = $null
    $units.Load((Join-Path $root "scripts\species\$name.xml"))
    foreach ($unit in Get-VoiceRows $units) {
        $id = $unit.sysname
        $voice = [string]$unit.voices
        # Original enemy vehicles without profiles and a silent trailer.
        if (($id -eq 'car_scud' -and $voice -eq 'scud_voices') -or
            ($id -eq 'tank_bremt72' -and $voice -eq 'bremt72_voices') -or
            ($id -eq 'car_ural_trailer' -and !$voice)) { continue }
        if (!$profiles.ContainsKey($voice)) { throw "$name.xml $id references missing voice '$voice'" }
        if ($id -in $repaired -and (!$profiles[$voice].ack_salute -or !$profiles[$voice].ack_move)) {
            throw "$id requires selection and movement voices"
        }
        $links++
    }
}
if (!$links) { throw 'No unit voice references found' }
Write-Host "Unit voice profiles OK: $links links checked."
$pmc = $doc.SelectNodes("//*[local-name()='Row'][*[local-name()='Cell'][1]='us_pmc']")
if ($pmc.Count -ne 1) { throw 'Expected a single us_pmc voice profile' }
$clips = @{}
foreach ($match in [regex]::Matches($pmc[0].OuterXml,'voices/([\w-]+)/([\w-]+)')) {
    if ($match.Groups[1].Value -eq 'death') { continue }
    if ($match.Groups[1].Value -ne 'ru_sso_01') { throw "Wrong PMC voice: $($match.Value)" }
    $clips[$match.Groups[2].Value] = $true
}
if ($clips.Count -ne 62) { throw "Unexpected number of PMC clips: $($clips.Count)" }
foreach ($id in $clips.Keys) {
    $path = Join-Path $root "sounds\voices\ru_sso_01\$id.wav"
    if (!(Test-Path -LiteralPath $path -PathType Leaf)) { throw "Missing PMC audio in mod: $id" }
}
$seen=@{}
foreach ($cell in $doc.GetElementsByTagName('Data')) {
    foreach ($match in [regex]::Matches($cell.InnerText,'voices/[\w-]+/[\w-]+')) {
        $name=$match.Value + '.wav'
        if ($seen.ContainsKey($name)) { continue }
        $seen[$name]=$true
        if (!(Test-Path -LiteralPath (Join-Path $root "sounds\$name") -PathType Leaf) -and
            !(Test-Path -LiteralPath (Join-Path $sounds $name) -PathType Leaf)) { throw "Missing $name" }
    }
}
if (!$seen.Count) { throw 'Empty voice catalog' }
Write-Host "Voice references OK: $($seen.Count) distinct WAV files. Language not checked."
