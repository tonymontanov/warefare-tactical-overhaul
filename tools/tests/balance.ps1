#requires -Version 5.1
$ErrorActionPreference = 'Stop'
$report = Join-Path $PSScriptRoot '..\balance.ps1'
$economy = @(& $report -View Economy)
if (!$economy.Count -or $economy[0].ReserveCost -le 0 -or
    @($economy.Mission | Select-Object -Unique).Count -ne $economy.Count) { throw 'Campaign reserves' }
$file = [IO.Path]::GetTempFileName()
try {
    @(
        '2026-12-11 20:00:00 [lua] balance mission start: other pool=40'
        '2026-12-12 20:00:00 [wto.dll] version 0.44 loaded'
        '2026-12-12 20:01:00 [lua] balance shop opened: demo pool=100'
        '2026-12-12 20:02:00 [lua] balance mission start: demo pool=80'
        '2026-12-12 20:03:00 [lua] balance left mission demo pool=130'
        '2026-12-12 20:03:00 pool dump (left mission demo, victory=true)'
        'command points (field +0x54): 130'
        '2026-12-12 20:04:00 [lua] balance mission start: demo pool=50'
        '2026-12-12 20:05:00 [lua] balance mission start: demo pool=60'
        '2026-12-12 20:06:00 [wto.dll] version 0.45 loaded'
        '2026-12-12 20:07:00 [lua] balance left mission demo pool=0'
    ) | Set-Content -LiteralPath $file -Encoding ASCII
    $runs = @(& $report -View Runs -Log $file -Since '2026-12-12')
    if ($runs.Count -ne 3 -or $runs[0].PrepNet -ne -20 -or $runs[0].BattleNet -ne 50 -or
        $runs[0].Victory -ne 'true' -or $null -ne $runs[1].Exit -or $null -ne $runs[1].Shop -or
        !$runs[2].Restart -or $null -ne $runs[2].BattleNet -or $runs[2].Exit -ne 0) { throw 'Campaign sessions' }
    Write-Host "balance OK ($($economy.Count) missions)"
} finally {
    Remove-Item -LiteralPath $file
}
