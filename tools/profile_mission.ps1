#requires -Version 5.1
<#
.SYNOPSIS
Статическая сводка сценариев. Время выполнения и FPS не измеряются.
.DESCRIPTION
Active — активны на старте. Unlimited — ExecNumber 0. LimitedRepeat — ExecNumber > 1.
Timers — число условий c_triggerTimeOut, включая неактивные на старте триггеры.
TopConditions — наиболее распространённые условия. Активность триггеров меняется по ходу миссии.
.EXAMPLE
.\tools\profile_mission.ps1 | Format-Table -AutoSize -Wrap
.EXAMPLE
.\tools\profile_mission.ps1 -Mission mission_xxx,mission_airport -Top 5
.EXAMPLE
.\tools\profile_mission.ps1 -Loops | Format-Table -AutoSize
Выводит кандидатов на повтор волн (WaveOr) и приказов без паузы.
Limit 0 означает отсутствие лимита. Это проверка структуры XML, а не наблюдение за боем.
#>
param(
    [string[]]$Mission,
    [ValidateRange(1,100)][int]$Top = 3,
    [switch]$Loops,
    [string]$Spawns = (Join-Path $PSScriptRoot '..\basis\spawns')
)

$ErrorActionPreference = 'Stop'
$files = @(Get-ChildItem -LiteralPath $Spawns -File -Filter '*.triggers' | Sort-Object Name)
if (!$files.Count) { throw "No trigger files found in $Spawns" }
foreach ($name in $Mission) {
    if ($name -notin $files.BaseName) { throw "Unknown mission: $name" }
}
foreach ($file in $files) {
    if ($Mission -and $file.BaseName -notin $Mission) { continue }
    $doc = [System.Xml.XmlDocument]::new()
    $doc.XmlResolver = $null
    $doc.Load($file.FullName)
    $triggers = $doc.SelectNodes('/Root/Trigger')
    if (!$triggers.Count) { throw "No triggers found in $($file.Name)" }
    if ($Loops) {
        foreach ($t in $triggers) {
            if ($t.ExecNumber -eq '1') { continue }
            $spawn = @($t.SelectNodes('Action[Name="a_spawnGroupToZone"]'))
            $dead = @($t.SelectNodes('Condition[Name="c_killedUnitGroup" and Param[2]="normal"]'))
            $moves = @($t.SelectNodes('Action[Name="a_moveGroupToZone" or Name="a_moveUnitToZone" or Name="a_moveUnitToVehicle"]'))
            $timers = @($t.SelectNodes('Condition[Name="c_triggerTimeOut"]'))
            $kind = $null
            $groups = @($spawn | ForEach-Object { $_.Param[0] } | Sort-Object -Unique)
            $checked = @($dead | ForEach-Object { $_.Param[0] } | Sort-Object -Unique)
            if ($groups.Count -and $t.any -eq '1' -and $checked.Count -gt 1 -and
                @($checked | Where-Object { $_ -notin $groups }).Count) {
                # Гибель группы, которую этот цикл больше не создаёт, может разрешить повтор.
                $kind = 'WaveOr'
            } elseif ($moves.Count -and !$spawn.Count -and
                !$t.SelectSingleNode('Action[Name="a_waitTime" and number(Param[1])>0]') -and
                !$t.SelectSingleNode("Action[Name='a_switchTriggerState' and Param[1]='deactivate' and Param[2]='$($t.guid)']")) {
                if ($timers.Count) { $kind = 'TimedMove' }
                elseif ($t.SelectSingleNode('Condition[Name="c_unitInZone" or Name="c_groupInZone"]')) { $kind = 'ZoneMove' }
                else { $kind = 'OtherMove' }
            }
            if ($kind) {
                [pscustomobject]@{
                    Mission = $file.BaseName
                    Id = [int]$t.guid
                    Kind = $kind
                    Limit = [int]$t.ExecNumber
                    Name = $t.Name
                    Checked = $checked -join ','
                    Created = $groups -join ','
                    TimerSec = ($timers | ForEach-Object { $_.SelectSingleNode("Param[1]").InnerText }) -join ','
                }
            }
        }
        continue
    }
    $conditions = $doc.SelectNodes('/Root/Trigger/Condition/Name')
    $common = $conditions | Group-Object InnerText |
        Sort-Object @{Expression='Count';Descending=$true}, Name |
        Select-Object -First $Top | ForEach-Object { "$($_.Name)=$($_.Count)" }
    [pscustomobject]@{
        Mission       = $file.BaseName
        Triggers      = $triggers.Count
        Active        = $doc.SelectNodes('/Root/Trigger[@active="1"]').Count
        Unlimited     = $doc.SelectNodes('/Root/Trigger[ExecNumber=0]').Count
        LimitedRepeat = $doc.SelectNodes('/Root/Trigger[ExecNumber>1]').Count
        Conditions    = $conditions.Count
        Timers        = $doc.SelectNodes('/Root/Trigger/Condition[Name="c_triggerTimeOut"]').Count
        TopConditions = $common -join ', '
    }
}
