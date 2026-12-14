# Verify the appended part only. A request to move the camera is not a measurement.
function Confirm-WtoBenchmark([string]$Log, [long]$Offset) {
    $stream = [IO.File]::OpenRead($Log)
    try {
        if ($stream.Length -le $Offset) { throw 'No new benchmark log' }
        $stream.Position = $Offset
        $reader = [IO.StreamReader]::new($stream, [Text.Encoding]::ASCII)
        $steps = @('^menu$', '^load 12_01$', '^view 1 at ', '^view 2 at ', '^view 3 at ', '^complete$')
        $step = 0
        $started = $false
        $autoPrompt = $false
        $lastView = 0
        $samples = @(0,0,0)
        $culture = [Globalization.CultureInfo]::InvariantCulture
        while ($null -ne ($line = $reader.ReadLine())) {
            if ($line -match '\[wto\.dll\] version ') {
                if ($started -or $line -notmatch 'engine access: ok') { throw 'Unexpected engine session' }
                $started = $true
            } elseif ($line -match '\[wto\.dll\] benchmark prompt: original=0 confirmed$' -and $step -eq 2) {
                $autoPrompt = $true
            } elseif ($line -match '\[wto\.dll\] bench: (.*)$') {
                $eventText = $Matches[1]
                if (!$started -or $step -ge $steps.Count -or $eventText -notmatch $steps[$step]) {
                    throw "Unexpected benchmark event: $eventText"
                }
                if ($step -ge 2 -and $step -le 4) {
                    $at = [double]::Parse(($eventText -split ' ')[-1], $culture)
                    if ($at -le $lastView) { throw 'Benchmark time did not advance' }
                    $lastView = $at
                }
                $step++
            } elseif ($step -ge 3 -and $step -le 5 -and
                      $line -match '\[wto\.dll\] camera: map=1 .* camera_x=([-0-9.]+) camera_y=([-0-9.]+)') {
                $x = [double]::Parse($Matches[1], $culture)
                $y = [double]::Parse($Matches[2], $culture)
                $targetX, $targetY = if ($step -eq 4) { 518.23,138.98 } else { 265.66,505.74 }
                if ([Math]::Abs($x-$targetX) -le 1 -and [Math]::Abs($y-$targetY) -le 1) {
                    $samples[$step-3]++
                }
            }
        }
        if ($step -ne $steps.Count -or ($samples | Measure-Object -Minimum).Minimum -lt 2) {
            throw "Incomplete benchmark: $step events, camera samples $samples"
        }
        Write-Host "Benchmark route verified. Camera samples: $samples"
        if ($autoPrompt) { Write-Host 'Automatic load confirmation verified' }
        else { Write-Warning 'Cannot verify automatic load confirmation' }
    } finally {
        if ($reader) { $reader.Dispose() }
        $stream.Dispose()
    }
}

# In-game automation for one known checkpoint. Never replace an existing userexec.
function Invoke-WtoBenchmark([string]$GameDir, [string]$Profiles, [scriptblock]$Run) {
    $profileId = [IO.File]::ReadAllText((Join-Path $Profiles 'current'))
    if ($profileId -cnotmatch '\A[0-9a-fA-F]{32}\z') { throw 'Unknown Warfare profile' }
    $save = Join-Path $Profiles "$profileId\saves\8cfc4578ae87e8dcf6e0831aaf595317.sav"
    $header = [Text.Encoding]::ASCII.GetString([byte[]](Get-Content -LiteralPath $save -Encoding Byte -TotalCount 22))
    if ($header -cnotmatch '\A12_01\x00{5}mission_xxx\x00\z') {
        throw 'Expected mission_xxx checkpoint 12_01'
    }
    $hash = (Get-FileHash -LiteralPath $save -Algorithm SHA256).Hash
    Write-Host "Checkpoint 12_01 SHA256 $hash"
    $scriptFile = Join-Path $PSScriptRoot 'benchmark.lua'
    $scriptHash = (Get-FileHash -LiteralPath $scriptFile).Hash
    $target = Join-Path $GameDir 'basis\userexec.lua'
    $log = Join-Path $GameDir 'wto_log.txt'
    $offset = if (Test-Path -LiteralPath $log) { (Get-Item -LiteralPath $log).Length } else { 0 }
    if (Get-Process warfare -ErrorAction SilentlyContinue) { throw 'Warfare is running' }
    [IO.File]::Copy($scriptFile, $target, $false)
    try {
        & $Run
    } finally {
        if ((Test-Path -LiteralPath $target -PathType Leaf) -and
            (Get-FileHash -LiteralPath $target).Hash -eq $scriptHash) {
            Remove-Item -LiteralPath $target -ErrorAction Stop
        } else {
            Write-Warning 'Temporary userexec.lua was changed or removed. No cleanup performed.'
        }
        if ((Get-FileHash -LiteralPath $save).Hash -ne $hash) { throw 'Checkpoint 12_01 changed' }
        Write-Host 'Checkpoint 12_01 unchanged'
    }
    Confirm-WtoBenchmark $log $offset
}
