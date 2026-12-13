#requires -Version 5.1
param([string]$Root = (Join-Path $PSScriptRoot '..\..\basis'))
$ErrorActionPreference = 'Stop'
function Read-ParcelTable($Path) {
    $doc=[xml]::new()
    $doc.XmlResolver=$null
    $doc.Load((Join-Path $Root $Path))
    return $doc
}
$doc = Read-ParcelTable 'spawns\mission_camp.triggers'
$triggers = @{}
foreach ($t in $doc.Root.Trigger) { $triggers[[int]$t.guid]=$t }
$groups = 'supp1','supp1b','supp2','supp2b','supp3','supp31','supp32'
foreach ($i in 5300..5309) {
    $t=$triggers[$i]
    if (!$t -or $t.active -ne '0' -or $t.ExecNumber -ne '1' -or $t.any -ne '0') { throw "Invalid parcel trigger $i" }
    foreach ($a in $t.Action) {
        if ($a.Name -eq 'a_switchTriggerState') {
            if ([int]$a.Param[1] -notin (5300..5309)) { throw "Story switch in $i" }
        } elseif ($a.Name -notin 'a_showZoneIcon','a_hideZoneIcon','a_showMessage','a_spawnUnitToZone') {
            throw "Unexpected side effect in $i : $($a.Name)"
        }
    }
}
function Assert-Conditions($Id,[string[]]$Expected) {
    $actual = @($triggers[$Id].Condition | ForEach-Object { $_.Name + ',' + ($_.Param -join ',') })
    if (Compare-Object $actual $Expected) { throw "Conditions $Id : $actual" }
}
Assert-Conditions 5300 'c_teamInZone,zone_a,usa,normal'
for ($i=0; $i -lt $groups.Count; $i++) {
    $g=$groups[$i]
    Assert-Conditions (5301+$i) @("c_groupTeam,$g,usa,normal","c_groupInZone,caravan_patrol6,$g,normal")
}
Assert-Conditions 5308 'c_triggerTimeOut,90'
Assert-Conditions 5309 'c_triggerTimeOut,0'
$messages=Read-ParcelTable 'locale\messages.xml'
$strings=Read-ParcelTable 'locale\strres.xml'
foreach ($key in 'wto_parcel_offer$','wto_parcel_done$','wto_parcel') {
    $table=if ($key -eq 'wto_parcel') { $strings } else { $messages }
    $rows=$table.SelectNodes("//*[local-name()='Row'][*[local-name()='Cell'][1]='$key']")
    if ($rows.Count -ne 1 -or !$rows[0].Cell[1].InnerText) { throw "Missing parcel string $key" }
}

# Replay the switches from the actual XML. Story triggers are external inputs.
function Invoke-ParcelStep([int]$Id) {
    if ($Id -in (5300..5309)) {
        if (!$state.live[$Id] -or $state.used[$Id]) { return }
        $state.live[$Id]=$false
        $state.used[$Id]=$true
    }
    foreach ($a in $triggers[$Id].Action) {
        $p=@($a.Param)
        if ($a.Name -eq 'a_switchTriggerState' -and [int]$p[1] -in (5300..5309)) {
            $state.live[[int]$p[1]]=($p[0] -eq 'activate')
        } elseif ($a.Name -eq 'a_showZoneIcon' -and $p[1] -eq 'caravan_patrol6' -and $p[2] -eq 'wto_parcel') {
            $state.icon=$true
        } elseif ($a.Name -eq 'a_hideZoneIcon' -and $p[0] -eq 'caravan_patrol6') {
            $state.icon=$false
        } elseif ($a.Name -eq 'a_showMessage' -and $p[0] -like 'wto_parcel_*') {
            $state.messages+=$p[0]
        } elseif ($a.Name -eq 'a_spawnUnitToZone') {
            if (($p -join ',') -ne 'wto_parcel_med101,car,car_hummer_medical,caravan_patrol5,usa,reserve,prm=?') {
                throw "Unexpected reward $p"
            }
            $state.cars++
        }
    }
}
foreach ($event in (5301..5308)+(2874,0)) {
    $state=@{live=@{};used=@{};icon=$false;cars=0;messages=@()}
    Invoke-ParcelStep 2860
    if ($event -eq 0) { Invoke-ParcelStep 2874 }
    Invoke-ParcelStep 5300
    if ($event -and (!$state.icon -or !$state.live[5308])) { throw 'Offer missing' }
    if ($event) { Invoke-ParcelStep $event }
    $success=$event -in (5301..5307)
    if ($success -and !$state.live[5309]) { throw "No reward for $event" }
    Invoke-ParcelStep 5309
    if ($state.icon -or ($state.live.Values -contains $true)) { throw "Incomplete cleanup after $event" }
    foreach ($i in 5300..5309) { Invoke-ParcelStep $i }
    $expected=if ($success) {'wto_parcel_offer,wto_parcel_done'} elseif ($event) {'wto_parcel_offer'} else {''}
    if ($state.cars -ne [int]$success -or ($state.messages -join ',') -ne $expected) { throw "Result for $event" }
}
Write-Host 'Parcel XML OK: 7 squads, timeout, early and late mission end'
