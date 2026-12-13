#requires -Version 5.1
# Synthetic CSV only. No ETW session or game process needed.
$ErrorActionPreference = 'Stop'
$scriptPath = Join-Path $PSScriptRoot '..\frame_times.ps1'
$prefix = Join-Path ([IO.Path]::GetTempPath()) ([guid]::NewGuid().ToString('N'))
$first = "$prefix-before.csv"
$second = "$prefix-after.csv"
function Assert-RejectedCsv([string[]]$Rows,[string]$Expected) {
    Set-Content -LiteralPath $second -Value $Rows -Encoding ASCII
    try { & $scriptPath -Csv $second | Out-Null }
    catch {
        if ($_.Exception.Message -like "$Expected*") { return }
        throw
    }
    throw "Accepted malformed sample, expected $Expected"
}
try {
    $rows = @('Application,ProcessID,SwapChainAddress,MsBetweenPresents','other.exe,1,1,999','warfare.exe,2,2,NA','warfare.exe,2,2,0')
    $rows += 100..1 | ForEach-Object { "warfare.exe,2,2,$_" }
    Set-Content -LiteralPath $first -Value $rows -Encoding ASCII
    Set-Content -LiteralPath $second -Value @('FrameTime','10.5','9.0','20.5') -Encoding ASCII
    $res = @(& $scriptPath -Csv $first -After $second)
    if ($res.Count -ne 3 -or $res[0].Intervals -ne 100 -or $res[1].Intervals -ne 3) { throw 'Unexpected interval counts' }
    if ($res[0].P50Ms -ne 50 -or $res[1].P50Ms -ne 10.5 -or $res[2].P50Ms -ne -39.5 -or
        $res[0].P95Ms -ne 95 -or $res[1].P95Ms -ne 20.5 -or $res[2].P95Ms -ne -74.5 -or
        $res[0].P99Ms -ne 99 -or $res[1].P99Ms -ne 20.5 -or $res[2].P99Ms -ne -78.5) {
        throw "Incorrect percentiles or comparison $($res | Out-String)"
    }
    if ($res[0].MaxMs -ne 100 -or $res[0].PeakStartSec -ne 0 -or
        $res[1].MaxMs -ne 20.5 -or $res[1].PeakStartSec -ne 0.020 -or
        $res[2].MaxMs -ne -79.5 -or $null -ne $res[2].PeakStartSec) {
        throw 'Incorrect peak, timestamp or difference'
    }
    Set-Content -LiteralPath $second -Encoding ASCII -Value @('FrameTime','15','100','100','1')
    $peak = & $scriptPath -Csv $second
    if ($peak.PeakStartSec -ne 0.015 -or $peak.MaxMs -ne 100) { throw 'Expected the first peak' }
    Assert-RejectedCsv @('FrameTime','-1','1','2') 'Invalid interval'
    Assert-RejectedCsv @('FrameTime','1') 'Not enough'
    Assert-RejectedCsv @('Other','1','2') 'Expected a comma'
    Assert-RejectedCsv @('ProcessID,FrameTime','1,10','2,10') 'Multiple processes'
    Assert-RejectedCsv @('SwapChainAddress,FrameTime','A,10','B,10') 'Multiple processes'
    Set-Content -LiteralPath $first -Encoding ASCII -Value @(
        'Application,FrameTime','warfare.exe,10.0004','WARFARE.EXE,10.0004',',999'
    )
    Set-Content -LiteralPath $second -Encoding ASCII -Value @('FrameTime','10.0006','10.0006')
    $res = @(& $scriptPath -Csv $first -After $second)
    if ($res[0].Intervals -ne 2 -or $res[0].P99Ms -ne 10) { throw 'Counted an unnamed process' }
    foreach ($key in 'P50Ms','P95Ms','P99Ms') {
        if ($res[1].$key -ne 10.001 -or $res[2].$key -ne 0) { throw "Premature rounding of $key" }
    }
    Assert-RejectedCsv @('Application,FrameTime',',10',',20') 'Not enough'
    Write-Host 'Frame time CSV tests OK (synthetic only)'
} finally {
    foreach ($path in $first,$second) {
        if (Test-Path -LiteralPath $path -PathType Leaf) { Remove-Item -LiteralPath $path -Force }
    }
}
