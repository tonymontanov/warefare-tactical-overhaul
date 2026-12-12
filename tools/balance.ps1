#requires -Version 5.1
# Campaign configuration and last recorded observations, never a reconstructed playthrough.
param([string]$Log = 'D:\Games\Warfare\wto_log.txt')
$ErrorActionPreference = 'Stop'
$recorded = @{}
$pending = $null
if (Test-Path -LiteralPath $Log -PathType Leaf) {
    foreach ($line in [IO.File]::ReadLines((Get-Item -LiteralPath $Log).FullName)) {
        if ($line -match '\[lua\] balance (shop opened:|mission start:|left mission) (\w+) pool=(\d+)') {
            $recorded[$Matches[2] + '/' + $Matches[1]] = [long]$Matches[3]
        } elseif ($line -match 'pool dump \((shop opened:|mission start:|left mission) (\w+)') {
            $pending = $Matches[2] + '/' + $Matches[1]
        } elseif ($line -match 'pool dump \(') {
            $pending = $null
        } elseif ($pending -and $line -match 'command points \(field \+0x54\): (\d+)') {
            $recorded[$pending] = [long]$Matches[1]
            $pending = $null
        }
    }
}
$doc = [Xml.XmlDocument]::new()
$doc.XmlResolver = $null
$doc.Load((Join-Path $PSScriptRoot '..\basis\scripts\species\spawns.xml'))
$values = @{}
foreach ($row in $doc.GetElementsByTagName('Row')) {
    $i = 0
    $v = @{}
    foreach ($cell in $row.GetElementsByTagName('Cell')) {
        $i++
        if ($cell.HasAttribute('ss:Index')) { $i = [int]$cell.GetAttribute('ss:Index') }
        $v[$i] = $cell.InnerText
    }
    if ($v[1]) { $values[$v[1]] = $v }
}
if ($values.sysname[5] -ne 'base_points' -or $values.sysname[6] -ne 'base_points_easy' -or
    $values.sysname[7] -ne 'bonus_points') { throw 'Unexpected spawns.xml schema' }
foreach ($id in 'intro','mission_camp','a3_region','mission3a','region1','mission11a','missionN2','mission_airport','missionN3','mission3c','mission3c2','mission_xxx') {
    if (!$values.ContainsKey($id)) { throw "Missing mission: $id" }
    [pscustomobject]@{
        Mission = $id
        Base = [int]$values[$id][5]
        Easy = [int]$values[$id][6]
        Bonus = [int]$values[$id][7]
        LastShop = $recorded["$id/shop opened:"]
        LastStart = $recorded["$id/mission start:"]
        LastExit = $recorded["$id/left mission"]
    }
}
