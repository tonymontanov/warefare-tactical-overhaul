#requires -Version 5.1
# Проверяем граф волн и приказов «Мести короля» непосредственно в XML.
$ErrorActionPreference = 'Stop'
[xml]$mission = Get-Content -Raw -Encoding UTF8 -LiteralPath (Join-Path $PSScriptRoot '..\..\basis\spawns\mission_xxx.triggers')
$triggers = @{}
$sources = @{}
foreach ($trigger in $mission.Root.Trigger) {
    $triggers.Add([int]$trigger.guid, $trigger)
    foreach ($action in $trigger.Action) {
        if ($action.Name -eq 'a_switchTriggerState') {
            $dest = [int]$action.Param[1]
            if (!$sources.ContainsKey($dest)) { $sources[$dest] = @() }
            $sources[$dest] += "$($action.Param[0]):$($trigger.guid)"
        }
    }
}

function Assert-FinaleTrigger([int]$Id, [int]$Count, [string[]]$From, [string[]]$Expected) {
    $t = $triggers[$Id]
    if (!$t -or $t.active -ne '0' -or $t.any -ne '0' -or $t.ExecNumber -ne "$Count") {
        throw "Unexpected trigger mode $Id"
    }
    # В том числе исключаем досрочный запуск из 4321 и прерывание таймера из 4301.
    if ((($sources[$Id] | Sort-Object) -join ' ') -cne (($From | Sort-Object) -join ' ')) {
        throw "Wrong incoming switches $Id ($($sources[$Id]))"
    }
    $actual = foreach ($node in $t.SelectNodes('Condition|Action')) {
        "$($node.Name) $($node.Param -join ' ')"
    }
    if (($actual -join '|') -cne ($Expected -join '|')) {
        throw "Wrong conditions or actions $Id ($($actual -join ' / '))"
    }
}

$zones = 'c_teamInZone sqtestusa usa invert','c_teamInZone buisnesscenter usa invert'
function Assert-FinaleWave($Group, $First, $Spawn, $Repeat, $Order, $Delay, $Zone, $Squads) {
    $next = "${Group}n"
    Assert-FinaleTrigger $First 1 'activate:4296' @(
        "c_killedUnitGroup $Group normal"
        "a_waitTime $Delay"
        "a_switchTriggerState activate $Spawn"
    )
    $actions = @(
        "a_switchTriggerState deactivate $Spawn"
        foreach ($squad in $Squads) {
            "a_spawnGroupToZone $next squad $squad $Zone terrorists prm=? prm=?"
        }
        "a_changeGroupBehavior $next aggressive"
        "a_changeGroupAiType mobile $next"
        "a_moveGroupToZone $next runzone2"
        "a_switchTriggerState activate $Repeat"
    )
    Assert-FinaleTrigger $Spawn 0 @("activate:$First","activate:$Repeat","deactivate:$Spawn") ($zones + $actions)
    Assert-FinaleTrigger $Repeat 0 @("activate:$Spawn","deactivate:$Repeat") @(
        "c_killedUnitGroup $next normal"
        "a_switchTriggerState deactivate $Repeat"
        "a_waitTime $Delay"
        "a_switchTriggerState activate $Spawn"
    )
    $conditions = @("c_killedUnitGroup $next invert") + $zones
    Assert-FinaleOrder $Order 4327 $next runzone2 90 $conditions
}

function Assert-FinaleOrder($Id, $Start, $Group, $Zone, $Delay, $Conditions) {
    $actions = @(
        "a_switchTriggerState deactivate $Id"
        "a_moveGroupToZone $Group $Zone"
        "a_waitTime $Delay"
        "a_switchTriggerState activate $Id"
    )
    Assert-FinaleTrigger $Id 0 @("activate:$Start","activate:$Id","deactivate:$Id") ($Conditions + $actions)
}

Assert-FinaleWave ca21 4166 5600 5601 5604 19 spawnenemy2 @(
    'ar_infantry_small_01','ar_infantry_pk','ar_infantry_rpg_squad_01','ar_infantry_pk'
)
Assert-FinaleWave ca23 4169 5602 5603 5605 30 spawnenemy @(
    'ar_infantry_rpg_squad_01','ar_sniper_squad_01','ar_infantry_rpg_squad_01','ar_infantry_pk'
)
Assert-FinaleTrigger 4327 1 'activate:4296' @(
    'c_triggerTimeOut 90'
    'a_switchTriggerState activate 5604'
    'a_switchTriggerState activate 5605'
)
Assert-FinaleOrder 4503 4505 ca31n runzone3 200 @('c_triggerTimeOut 200','c_killedUnitGroup ca31n invert')
Assert-FinaleOrder 4502 4507 ca32n runzone3 200 @('c_triggerTimeOut 200','c_killedUnitGroup ca32n invert')
Write-Host 'Finale OK'
