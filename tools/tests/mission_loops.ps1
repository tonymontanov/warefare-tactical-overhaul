#requires -Version 5.1
$ErrorActionPreference = 'Stop'
$report = Join-Path $PSScriptRoot '..\profile_mission.ps1'
$dir = Join-Path ([IO.Path]::GetTempPath()) ('wto-loops-' + [guid]::NewGuid().ToString('N'))
$path = Join-Path $dir 'example.triggers'
New-Item -ItemType Directory -Path $dir | Out-Null
try {
    $wave = '<Condition><Name>c_killedUnitGroup</Name><Param>first</Param><Param>normal</Param></Condition>
        <Condition><Name>c_killedUnitGroup</Name><Param>next</Param><Param>normal</Param></Condition>
        <Action><Name>a_spawnGroupToZone</Name><Param>next</Param><Param>squad</Param></Action>'
    $move = '<Condition><Name>c_triggerTimeOut</Name><Param>90</Param></Condition>
        <Action><Name>a_moveGroupToZone</Name><Param>next</Param><Param>dest</Param></Action>'
    $wait = '<Action><Name>a_waitTime</Name><Param>90</Param></Action>'
    $stop = '<Action><Name>a_switchTriggerState</Name><Param>deactivate</Param><Param>7</Param></Action>'
    $xml = "<Root>
        <Trigger guid='1' any='1'><ExecNumber>0</ExecNumber>$wave</Trigger>
        <Trigger guid='2' any='0'><ExecNumber>0</ExecNumber>$wave</Trigger>
        <Trigger guid='3' any='1'><ExecNumber>1</ExecNumber>$wave</Trigger>
        <Trigger guid='4' any='1'><ExecNumber>10</ExecNumber>$wave</Trigger>
        <Trigger guid='5'><ExecNumber>0</ExecNumber>$move</Trigger>
        <Trigger guid='6'><ExecNumber>0</ExecNumber>$move$wait</Trigger>
        <Trigger guid='7'><ExecNumber>0</ExecNumber>$move$stop</Trigger>
    </Root>"
    Set-Content -LiteralPath $path -Value $xml -Encoding ASCII
    $rows = @(& $report -Spawns $dir -Loops)
    if (($rows.Id -join ',') -ne '1,4,5' -or ($rows.Kind -join ',') -ne 'WaveOr,WaveOr,TimedMove' -or
        $rows[1].Limit -ne 10 -or $rows[2].TimerSec -ne '90') { throw 'Incorrect loop classification' }
    if ((& $report -Spawns $dir).Triggers -ne 7) { throw 'Default summary changed' }
} finally {
    if (Test-Path -LiteralPath $path) { Remove-Item -LiteralPath $path }
    Remove-Item -LiteralPath $dir
}
$all = @(& $report -Loops)
if ($all.Mission -contains 'mission_xxx') { throw 'Review new repeat candidates in the finale' }
Write-Host "Mission loop audit OK ($($all.Count) candidates outside finale)"
