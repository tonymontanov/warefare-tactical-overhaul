#requires -Version 5.1
# See docs/framework/PERFORMANCE.md. No game launch or process modification.
[CmdletBinding(DefaultParameterSetName='Read')]
param(
    [Parameter(Mandatory,ParameterSetName='Read',Position=0)][string]$Csv,
    [Parameter(ParameterSetName='Read')][string]$After,
    [Parameter(Mandatory,ParameterSetName='Capture')][string]$Capture,
    [Parameter(ParameterSetName='Capture')][ValidateRange(1,600)][int]$Seconds=60,
    [Parameter(ParameterSetName='Capture')][ValidateRange(0,120)][int]$Delay=10
)
$ErrorActionPreference='Stop'

function Measure-Intervals([string]$Path) {
    $values = [Collections.Generic.List[double]]::new()
    $keys = @{}
    $elapsed = $peak = $peakStart = 0.0
    $field = $null
    Import-Csv -LiteralPath $Path | ForEach-Object {
        if (!$field) {
            $PSItemNames = $_.PSObject.Properties.Name
            $hasApplication = 'Application' -in $PSItemNames
            $field = 'MsBetweenPresents','FrameTime' | Where-Object { $_ -in $PSItemNames } | Select-Object -First 1
            if (!$field) { throw 'Expected a comma-separated CSV with MsBetweenPresents or FrameTime (milliseconds).' }
        }
        if (!$hasApplication -or $_.Application -ieq 'warfare.exe') {
            $raw = $_.$field
            if ($raw -and $raw -ne 'NA') {
                $ms = [double]::Parse($raw,[Globalization.NumberStyles]::Float,[cultureinfo]::InvariantCulture)
                if ([double]::IsInfinity($ms) -or [double]::IsNaN($ms) -or $ms -lt 0) { throw "Invalid interval: $raw" }
                if ($ms -gt 0) {
                    $keys["$($_.ProcessID)/$($_.SwapChainAddress)"]=$true
                    if ($ms -gt $peak) { $peak = $ms; $peakStart = $elapsed }
                    $elapsed += $ms
                    $values.Add($ms)
                }
            }
        }
    }
    if ($keys.Count -gt 1) { throw 'Multiple processes or swap chains. Select one before comparing.' }
    $n = $values.Count
    if ($n -lt 2) { throw "Not enough Warfare intervals: $Path" }
    $values.Sort()
    $result = [ordered]@{ Sample=$Path; Intervals=$n; MaxMs=$peak; PeakStartSec=$peakStart/1000.0 }
    foreach ($p in 50,95,99) {
        $result["P${p}Ms"] = $values[[int][math]::Ceiling($p*$n/100)-1]
    }
    [pscustomobject]$result
}

function Write-IntervalSummary($Sample) {
    # Keep full precision in the source object for the difference between samples.
    [pscustomobject]@{ Sample=$Sample.Sample; Intervals=$Sample.Intervals
        P50Ms=[math]::Round($Sample.P50Ms,3)
        P95Ms=[math]::Round($Sample.P95Ms,3)
        P99Ms=[math]::Round($Sample.P99Ms,3)
        MaxMs=[math]::Round($Sample.MaxMs,3)
        PeakStartSec=if ($null -ne $Sample.PeakStartSec) { [math]::Round($Sample.PeakStartSec,3) } }
}

function Save-Presents([string]$OutputPath) {
    $game = @(Get-Process -Name warfare -ErrorAction SilentlyContinue)
    if ($game.Count -ne 1) { throw 'Start exactly one Warfare instance and load your save first.' }
    if (Test-Path -LiteralPath $OutputPath) { throw "Already exists: $OutputPath" }
    $session = 'WTO_' + [guid]::NewGuid().ToString('N')
    $trace = Join-Path ([IO.Path]::GetTempPath()) "$session.etl"
    Write-Host "Return to Warfare. Capture in $Delay seconds, duration $Seconds seconds."
    Start-Sleep -Seconds $Delay
    if ($game[0].HasExited) { throw 'Warfare exited.' }
    try {
        & logman.exe create trace $session -p Microsoft-Windows-D3D9 '0xffffffffffffffff' 5 -o $trace -ets | Out-Host
        if ($LASTEXITCODE) { throw 'Cannot start D3D9 trace. Check ETW permissions.' }
        try { Start-Sleep -Seconds $Seconds }
        finally {
            & logman.exe stop $session -ets | Out-Host
            if ($LASTEXITCODE) { throw "Cannot stop ETW session $session" }
        }
        if ($game[0].HasExited) { throw 'Warfare exited during capture. Repeat the measurement.' }
        $previous = @{}
        $data = @(Get-WinEvent -Path $trace -Oldest | Where-Object {
            $_.ProviderName -eq 'Microsoft-Windows-D3D9' -and $_.Id -eq 1 -and $_.ProcessId -eq $game[0].Id
        } | ForEach-Object {
            $chain = [string]$_.Properties[0].Value
            $stamp = $_.TimeCreated.Ticks
            if ($previous.ContainsKey($chain)) {
                $ms = ($stamp - $previous[$chain])/10000.0
                [pscustomobject]@{ Application='warfare.exe'; ProcessID=$game[0].Id; SwapChainAddress=$chain
                    MsBetweenPresents=$ms.ToString('F4',[cultureinfo]::InvariantCulture) }
            }
            $previous[$chain] = $stamp
        })
        if (!$data.Count) { throw 'No Warfare D3D9 Present intervals found.' }
        $data | Export-Csv -LiteralPath $OutputPath -NoClobber -NoTypeInformation -Encoding UTF8
    } finally {
        if (Test-Path -LiteralPath $trace -PathType Leaf) { Remove-Item -LiteralPath $trace -Force }
    }
}

if ($Capture) { Save-Presents $Capture; $Csv=$Capture }
$before = Measure-Intervals $Csv
Write-IntervalSummary $before
if ($After) {
    $new = Measure-Intervals $After
    Write-IntervalSummary $new
    Write-IntervalSummary @{ Sample='After - before'; Intervals=$null
        P50Ms=$new.P50Ms-$before.P50Ms
        P95Ms=$new.P95Ms-$before.P95Ms
        P99Ms=$new.P99Ms-$before.P99Ms
        MaxMs=$new.MaxMs-$before.MaxMs; PeakStartSec=$null }
}
