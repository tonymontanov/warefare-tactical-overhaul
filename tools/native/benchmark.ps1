# Verify the appended part only. A request to move the camera is not a measurement.
function Confirm-WtoBenchmark([string]$Log, [long]$Offset,
                              [string]$Checkpoint='12_01', [switch]$Motion, [switch]$Reload) {
    $stream = [IO.File]::OpenRead($Log)
    try {
        if ($stream.Length -le $Offset) { throw 'No new benchmark log' }
        $stream.Position = $Offset
        $reader = [IO.StreamReader]::new($stream, [Text.Encoding]::ASCII)
        $steps = @('^menu$', "^load $Checkpoint$")
        $map = 1
        if ($Reload) {
            $steps += "^reload $Checkpoint$"
            $map++
        }
        $first = $steps.Count
        $steps += '^view 1 at '
        if ($Checkpoint -eq '12_01') { $steps += @('^view 2 at ', '^view 3 at ') }
        $steps += '^complete$'
        $step = 0
        $started = $false
        $prompts = $maps = 0
        $lastView = 0
        $samples = [int[]]::new($steps.Count - $first - 1)
        $minimum = @(9999,9999,9999)
        $maximum = @(-9999,-9999,-9999)
        $culture = [Globalization.CultureInfo]::InvariantCulture
        while ($null -ne ($line = $reader.ReadLine())) {
            if ($line -match '\[wto\.dll\] version ') {
                if ($started -or $line -notmatch 'engine access: ok') { throw 'Unexpected engine session' }
                $started = $true
            } elseif ($line -match '\[wto\.dll\] benchmark prompt: original=0 confirmed$' -and $step -eq 2+$prompts) {
                $prompts++
            } elseif ($Reload -and $line -match '\[wto\.dll\] air: manager \S+ \(map (\d+)\)') {
                if ($step -ne 2+$maps -or [int]$Matches[1] -ne $maps+1) { throw 'Unexpected tactical map' }
                $maps++
            } elseif ($line -match '\[wto\.dll\] bench: (.*)$') {
                $eventText = $Matches[1]
                if (!$started -or $step -ge $steps.Count -or $eventText -notmatch $steps[$step]) {
                    throw "Unexpected benchmark event: $eventText"
                }
                if ($step -ge $first -and $step -lt $steps.Count-1) {
                    $at = [double]::Parse(($eventText -split ' ')[-1], $culture)
                    if ($at -le $lastView) { throw 'Benchmark time did not advance' }
                    $lastView = $at
                }
                $step++
            } elseif ($step -gt $first -and $step -lt $steps.Count -and
                      $line -match "\[wto\.dll\] camera: map=$map game_s=([0-9.]+) camera_x=([-0-9.]+) camera_y=([-0-9.]+)") {
                $index = $step - $first - 1
                $time = [double]::Parse($Matches[1], $culture)
                $x = [double]::Parse($Matches[2], $culture)
                $y = [double]::Parse($Matches[3], $culture)
                $targetX, $targetY = if ($index -eq 1) { 518.23,138.98 } else { 265.66,505.74 }
                $tolerance = 1
                if ($Motion) {
                    $t = 1 - [Math]::Abs(21.0 - ($time - $lastView)) / 21
                    $targetX += 80*$t - 40
                    $targetY += 40*$t - 20
                    $tolerance = 4
                }
                if ($Checkpoint -ne '12_01' -or
                    ([Math]::Abs($x-$targetX) -le $tolerance -and [Math]::Abs($y-$targetY) -le $tolerance)) {
                    $samples[$index]++
                    $minimum[$index] = [Math]::Min([double]$minimum[$index],$x)
                    $maximum[$index] = [Math]::Max([double]$maximum[$index],$x)
                }
            }
        }
        if ($step -ne $steps.Count -or ($samples | Measure-Object -Minimum).Minimum -lt 2) {
            throw "Incomplete benchmark: $step events, camera samples $samples"
        }
        if ($Motion) {
            foreach ($i in 0..2) {
                if ($maximum[$i]-$minimum[$i] -lt 20) { throw "No camera movement in view $($i+1)" }
            }
        }
        Write-Host "Benchmark route verified. Camera samples: $samples"
        if ($Reload -and ($maps -ne 2 -or $prompts -ne 2)) { throw 'Unconfirmed reload' }
        if ($prompts -eq $map) { Write-Host 'Automatic load confirmation verified' }
        else { Write-Warning 'Cannot verify automatic load confirmation' }
    } finally {
        if ($reader) { $reader.Dispose() }
        $stream.Dispose()
    }
}

# Only known checkpoints. Never replace a userexec or a save in the active profile.
function Invoke-WtoBenchmark([string]$GameDir, [string]$Profiles, [scriptblock]$Run,
                             [switch]$Motion, [switch]$Reload,
                             [ValidateSet('4_10','8_09')][string]$ArchiveSave,
                             [string]$ArchiveDir='D:\Games\_wto_backups\profiles_2026-11-11\5ccac5cc7f9605fc8aa2e0c70c119942\saves') {
    $profileId = [IO.File]::ReadAllText((Join-Path $Profiles 'current'))
    if ($profileId -cnotmatch '\A[0-9a-fA-F]{32}\z') { throw 'Unknown Warfare profile' }
    $dir = Join-Path $Profiles "$profileId\saves"
    $name, $mission, $id = '12_01','mission_xxx','8cfc4578ae87e8dcf6e0831aaf595317'
    if ($ArchiveSave) {
        if ($Motion) { throw 'Motion route requires 12_01' }
        $name = $ArchiveSave
        $mission, $id = if ($name -eq '4_10') { 'mission3a','000491131f61c54c42670aabf7071a68' }
                        else { 'mission_airport','00534bc59a1698f3691033a9b533af32' }
    }
    $save = Join-Path $dir "$id.sav"
    $source = if ($ArchiveSave) { Join-Path $ArchiveDir "$id.sav" } else { $save }
    $expected = $name + ([string][char]0)*5 + $mission + [char]0
    $header = [Text.Encoding]::ASCII.GetString([byte[]](Get-Content -LiteralPath $source -Encoding Byte -TotalCount $expected.Length))
    if ($header -cne $expected) { throw "Expected $mission checkpoint $name" }
    $hash = (Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash
    Write-Host "Checkpoint $name SHA256 $hash"
    $scriptFile = Join-Path $PSScriptRoot 'benchmark.lua'
    $config = 'local motion, reload, checkpoint = false, false, "12_01"'
    $body = [IO.File]::ReadAllText($scriptFile)
    if (!$body.Contains($config)) { throw 'Unknown benchmark template' }
    $options = 'local motion, reload, checkpoint = {0}, {1}, "{2}"' -f $Motion.ToString().ToLowerInvariant(),$Reload.ToString().ToLowerInvariant(),$name
    $bytes = [Text.Encoding]::UTF8.GetBytes($body.Replace($config,$options))
    $sha = [Security.Cryptography.SHA256]::Create()
    try { $scriptHash = [BitConverter]::ToString($sha.ComputeHash($bytes)).Replace('-','') }
    finally { $sha.Dispose() }
    $target = Join-Path $GameDir 'basis\userexec.lua'
    $log = Join-Path $GameDir 'wto_log.txt'
    $offset = if (Test-Path -LiteralPath $log) { (Get-Item -LiteralPath $log).Length } else { 0 }
    if (Get-Process warfare -ErrorAction SilentlyContinue) { throw 'Warfare is running' }
    $copied = $false
    $stream = [IO.File]::Open($target,[IO.FileMode]::CreateNew)
    try {
        try { $stream.Write($bytes,0,$bytes.Length) } finally { $stream.Dispose() }
        if ($ArchiveSave) {
            [IO.File]::Copy($source,$save,$false)
            $copied = $true
            if ((Get-FileHash -LiteralPath $save).Hash -ne $hash) { throw 'Archive copy mismatch' }
        }
        & $Run
    } finally {
        if ((Test-Path -LiteralPath $target -PathType Leaf) -and
            (Get-FileHash -LiteralPath $target).Hash -eq $scriptHash) {
            Remove-Item -LiteralPath $target -ErrorAction Stop
        } else {
            Write-Warning 'Temporary userexec.lua was changed or removed. No cleanup performed.'
        }
        if (!$ArchiveSave -or $copied) {
            if ((Get-FileHash -LiteralPath $save).Hash -ne $hash) { throw "Checkpoint $name changed" }
            if ($copied) { Remove-Item -LiteralPath $save -ErrorAction Stop }
            Write-Host "Checkpoint $name unchanged"
        }
    }
    Confirm-WtoBenchmark $log $offset $name -Motion:$Motion -Reload:$Reload
}
