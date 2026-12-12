#requires -Version 5.1
<#
.SYNOPSIS
Read-only campaign budget report. Default: current XML and independent last readings.
.DESCRIPTION
-View Economy: reserve quantities and cost at XML list prices, before upgrades.
TaskSum counts each a_incTaskCounter declaration once, not actual rewards.
-View Runs: starts and exits, including incomplete runs. Shop-only visits are omitted.
A new shop supersedes the old one. Reopens, loads and restarts can break continuity.
Restart marks a process restart between start and exit; balance logs have no save ID.
PrepNet includes the mission grant and purchases/refunds. BattleNet is a pool delta,
not gross income. Neither uses current XML to infer historical prices or rewards.
-Since uses local log timestamps and omits earlier readings, not configuration.
.EXAMPLE
.\tools\balance.ps1 -View Runs -Since 2026-12-13 | Format-Table -AutoSize
#>
param(
    [string]$Log = 'D:\Games\Warfare\wto_log.txt',
    [ValidateSet('Last','Economy','Runs')][string]$View = 'Last',
    [datetime]$Since = [datetime]::MinValue
)
$ErrorActionPreference = 'Stop'
$basis = Join-Path $PSScriptRoot '..\basis'
$lua = Join-Path $basis 'scripts\lua'
$missions = @()
foreach ($line in Get-Content -LiteralPath (Join-Path $lua 'spawns.lua')) {
    if ($line -match '^\s*HiddenMissions\s*=') { break }
    if ($line -match '^\s*\[(\d+)\]\s*=\s*"(\w+)"') {
        if ([int]$Matches[1] -ne $missions.Count+1) { throw "Unexpected mission order: $line" }
        $missions += $Matches[2]
    }
}
if (!$missions.Count) { throw 'No campaign missions found' }

function Read-BalanceXml([string]$Relative) {
    $doc = [Xml.XmlDocument]::new()
    $doc.XmlResolver = $null
    $doc.Load((Join-Path $basis $Relative))
    return $doc
}

function Read-BalanceTable([string]$Name, [string[]]$Columns) {
    $doc = Read-BalanceXml "scripts\species\$Name.xml"
    $byId = @{}
    foreach ($table in $doc.GetElementsByTagName('Table')) {
        $fields = @{}
        foreach ($row in $table.GetElementsByTagName('Row')) {
            $i = 0
            $values = @{}
            foreach ($cell in $row.GetElementsByTagName('Cell')) {
                $i++
                if ($cell.HasAttribute('ss:Index')) { $i = [int]$cell.GetAttribute('ss:Index') }
                $values[$i] = $cell.FirstChild.InnerText
            }
            if ($values[1] -eq 'sysname') {
                foreach ($k in $values.Keys) {
                    if ($values[$k] -in $Columns) { $fields[$values[$k]] = $k }
                }
            } elseif ($values[1] -and $fields.Count -eq $Columns.Count) {
                $record = @{}
                foreach ($column in $Columns) { $record[$column] = $values[$fields[$column]] }
                $byId[$values[1]] = $record
            }
        }
    }
    if (!$byId.Count) { throw "Unexpected $Name.xml schema" }
    return $byId
}

function Get-BalanceEvents {
    if (!(Test-Path -LiteralPath $Log -PathType Leaf)) { return }
    $version = $null
    $session = 0
    $pending = $null
    $previous = $null
    $eventPattern = '(shop opened:|mission start:|left mission) (\w+)'
    foreach ($line in [IO.File]::ReadLines((Get-Item -LiteralPath $Log).FullName)) {
        if ($line -match '\[wto\.dll\] version (\S+) loaded') {
            $session++
            $version = $Matches[1]
            $pending = $null
            continue
        }
        if ($line -match "\[lua\] balance $eventPattern pool=(-?\d+)") {
            $phase, $mission, $points = $Matches[1], $Matches[2], [long]$Matches[3]
            $stamp = $line
            $victory = $null
            $pending = $null
        } elseif ($line -match 'pool dump \(') {
            $pending = $null
            if ($line -match "pool dump \($eventPattern(?:, victory=(true|false))?\)") {
                $pending = $Matches
                $stamp = $line
                if ($line -match 'wto\.dll ([\d.]+)') { $version = $Matches[1] }
            }
            continue
        } elseif ($pending -and $line -match 'command points \(field \+0x54\): (-?\d+)') {
            $phase, $mission, $points = $pending[1], $pending[2], [long]$Matches[1]
            $victory = $pending[3]
            $pending = $null
        } else { continue }
        $time = $null
        if ($stamp -match '^(\d{4}-\d\d-\d\d \d\d:\d\d:\d\d)') { $time = $Matches[1] }
        if ($Since -ne [datetime]::MinValue -and (!$time -or [datetime]$time -lt $Since)) { continue }
        $event = [pscustomobject]@{Phase=$phase; Mission=$mission; Points=$points; Time=$time
            Version=$version; Session=$session; Victory=$victory}
        # A verbose dump can follow a short balance line. Keep the victory flag if present.
        if ($previous -and $time -and $previous.Time -eq $time -and
            $previous.Session -eq $session -and $previous.Phase -eq $phase -and
            $previous.Mission -eq $mission -and $previous.Points -eq $points) {
            if ($victory) { $previous.Victory = $victory }
            continue
        }
        if ($previous) { $previous }
        $previous = $event
    }
    if ($previous) { $previous }
}

if ($View -eq 'Runs') {
    $shop = $null
    $run = $null
    foreach ($event in Get-BalanceEvents) {
        if ($run -and ($event.Phase -ne 'left mission' -or $event.Mission -ne $run.Mission)) {
            $run
            $run = $null
        }
        if ($event.Phase -eq 'shop opened:') { $shop = $event; continue }
        if (!$run) {
            $run = [pscustomobject]@{
                Started=$null; Mission=$event.Mission; Version=$null
                Shop=$null; Start=$null; Exit=$null; PrepNet=$null; BattleNet=$null
                Restart=$null; Victory=$null; Ended=$null; EndVersion=$null
            }
        }
        if ($event.Phase -eq 'mission start:') {
            $session = $event.Session
            $run.Started = $event.Time
            $run.Version = $event.Version
            $run.Start = $event.Points
            if ($shop -and $shop.Session -eq $session -and $shop.Mission -eq $event.Mission) {
                $run.Shop = $shop.Points
                $run.PrepNet = $run.Start - $run.Shop
            }
        } else {
            $run.Exit = $event.Points
            $run.Ended = $event.Time
            $run.EndVersion = $event.Version
            $run.Victory = $event.Victory
            if ($null -ne $run.Start) {
                $run.Restart = $session -ne $event.Session
                if ($run.Version -eq $event.Version) { $run.BattleNet = $run.Exit - $run.Start }
            }
            $run
            $run = $null
        }
        $shop = $null
    }
    if ($run) { $run }
    return
}

$values = Read-BalanceTable spawns @('base_points','base_points_easy','bonus_points')
$recorded = @{}
if ($View -eq 'Last') {
    foreach ($event in Get-BalanceEvents) { $recorded["$($event.Mission)/$($event.Phase)"] = $event.Points }
} else {
    $prices = @{}
    foreach ($type in 'Car','Tank','Squad','Heli') {
        $table = if ($type -eq 'Heli') { 'helicopters' } else { $type + 's' }
        $prices[$type] = Read-BalanceTable $table @('cost')
    }
    $stocks = @{}
    $id = $null
    foreach ($line in Get-Content -LiteralPath (Join-Path $lua 'reserves.lua')) {
        $line = ($line -replace '--.*$','').Trim()
        if (!$line) { continue }
        if ($line -match '^(\w+)\s*=\s*function\(\)') {
            $id = $Matches[1]
            $stocks[$id] = @{ Count=0; Cost=0 }
        } elseif ($line -match '^end,?$') { $id=$null }
        elseif ($id -in $missions) {
            if ($line -notmatch '^add(Car|Tank|Squad|Heli)\(\s*"(\w+)"\s*,\s*(\d+)\s*\)$') {
                throw "Unsupported reserve in $id - $line"
            }
            $price = $prices[$Matches[1]][$Matches[2]].cost
            $quantity = [int]$Matches[3]
            if ($price -notmatch '^\d+$') { throw "Missing or invalid cost for $line" }
            $stocks[$id].Count += $quantity
            $stocks[$id].Cost += [int]$price * $quantity
        }
    }
}

foreach ($id in $missions) {
    if (!$values.ContainsKey($id)) { throw "Missing mission: $id" }
    $row = [ordered]@{
        Mission=$id; Base=[int]$values[$id].base_points
        Easy=[int]$values[$id].base_points_easy; Bonus=[int]$values[$id].bonus_points
    }
    if ($View -eq 'Last') {
        $row.LastShop = $recorded["$id/shop opened:"]
        $row.LastStart = $recorded["$id/mission start:"]
        $row.LastExit = $recorded["$id/left mission"]
    } else {
        if (!$stocks.ContainsKey($id)) { throw "Missing reserve: $id" }
        $row.Units = $stocks[$id].Count
        $row.ReserveCost = $stocks[$id].Cost
        $doc = Read-BalanceXml "spawns\$id.triggers"
        $tasks = $doc.SelectNodes('//Action[Name="a_incTaskCounter"]')
        $row.Tasks = $tasks.Count
        $row.TaskSum = 0
        foreach ($task in $tasks) { $row.TaskSum += [int]$task.SelectSingleNode('Param').InnerText }
    }
    [pscustomobject]$row
}
