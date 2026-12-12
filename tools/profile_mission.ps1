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
#>
param(
    [string[]]$Mission,
    [ValidateRange(1,100)][int]$Top = 3
)

$ErrorActionPreference = 'Stop'
$directory = Join-Path $PSScriptRoot '..\basis\spawns'
$files = @(Get-ChildItem -LiteralPath $directory -File -Filter '*.triggers' | Sort-Object Name)
if (!$files.Count) { throw "No trigger files found in $directory" }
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
