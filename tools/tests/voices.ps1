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
foreach ($name in 'humans','squads','cars','tanks','helicopters','airplanes') {
    $units = [xml]::new()
    $units.XmlResolver = $null
    $units.Load((Join-Path $root "scripts\species\$name.xml"))
    foreach ($unit in Get-VoiceRows $units) {
        $id = $unit.sysname
        $voice = [string]$unit.voices
        # Silent trailer.
        if ($id -eq 'car_ural_trailer' -and !$voice) { continue }
        if ($name -eq 'squads' -and $id -match '^us_(cia_team_01|pmc_team_01)(__|$)' -and
            $profiles[$voice].ack_salute -notlike 'voices/wto_en/assault/generic/*') { throw "Wrong assault profile: $id" }
        if (!$profiles.ContainsKey($voice)) { throw "$name.xml $id references missing voice '$voice'" }
        if ($id -in $repaired -and (!$profiles[$voice].ack_salute -or !$profiles[$voice].ack_move)) {
            throw "$id requires selection and movement voices"
        }
        $links++
    }
}
if (!$links) { throw 'No unit voice references found' }
Write-Host "Unit voice profiles OK: $links links checked."
$expected=@{
    us_pmc='wto_en/infantry/personal'
    us_cia_voices='wto_en/assault/generic'
    us_ranger_voices='wto_en/assault/generic'
    us_infantry_ptur_voices='wto_en/atgm/generic'
}
foreach ($key in 'saudi_guards','saudi_police','saudi_bodyguard','saudi_king','saudi_sheih','saudi_sniper') {
    $expected[$key]=$key
}
foreach ($key in $expected.Keys) {
    foreach ($action in 'ack_salute','ack_move') {
        if ($key -eq 'saudi_sheih' -and $action -eq 'ack_move') { continue }
        $clips=$profiles[$key][$action]
        if (!$clips -or ($clips.Split(',').Trim() -notlike "voices/$($expected[$key])/*")) {
            throw "Wrong $action for $key ($clips)"
        }
    }
}
$seen=@{}
foreach ($cell in $doc.GetElementsByTagName('Data')) {
    foreach ($match in [regex]::Matches($cell.InnerText,'voices/(?:[\w-]+/)+[\w-]+')) {
        $name=$match.Value + '.wav'
        if ($seen.ContainsKey($name)) { continue }
        $seen[$name]=$true
        if (!(Test-Path -LiteralPath (Join-Path $root "sounds\$name") -PathType Leaf) -and
            ($name -like 'voices/wto_en/*' -or !(Test-Path -LiteralPath (Join-Path $sounds $name) -PathType Leaf))) { throw "Missing $name" }
    }
}
if (!$seen.Count) { throw 'Empty voice catalog' }
Write-Host "Voice references OK: $($seen.Count) distinct WAV files. Language not checked."
