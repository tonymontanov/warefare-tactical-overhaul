$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot '..\native\benchmark.ps1')
$root = Join-Path ([IO.Path]::GetTempPath()) ('wto-bench-' + [guid]::NewGuid().ToString('N'))
$basis = Join-Path $root 'basis'
$file = Join-Path $basis 'userexec.lua'
$current = Join-Path $root 'current'
$journal = Join-Path $root 'wto_log.txt'
$route = @(
    'version 0.60 loaded; engine access: ok', 'bench: menu', 'bench: load 12_01'
    'benchmark prompt: original=0 confirmed'
    'bench: view 1 at 1', 'camera: map=1 game_s=10 camera_x=265.66 camera_y=505.74'
    'camera: map=1 game_s=20 camera_x=265.66 camera_y=505.74'
    'bench: view 2 at 43', 'camera: map=1 game_s=50 camera_x=518.23 camera_y=138.98'
    'camera: map=1 game_s=60 camera_x=518.23 camera_y=138.98'
    'bench: view 3 at 85', 'camera: map=1 game_s=90 camera_x=265.66 camera_y=505.74'
    'camera: map=1 game_s=100 camera_x=265.66 camera_y=505.74', 'bench: complete'
) | ForEach-Object { "[wto.dll] $_" }
$profileDir = Join-Path $root '0123456789abcdef0123456789abcdef'
$saves = Join-Path $profileDir 'saves'
$save = Join-Path $saves '8cfc4578ae87e8dcf6e0831aaf595317.sav'
$expected = "12_01`0`0`0`0`0mission_xxx`0"
function Get-Process { return $null }
[void][IO.Directory]::CreateDirectory($basis)
try {
    [IO.File]::WriteAllText($current, '0123456789abcdef0123456789abcdef')
    [void][IO.Directory]::CreateDirectory($saves)
    [IO.File]::WriteAllText($save, $expected)
    [IO.File]::WriteAllLines($journal, [string[]]$route)
    try { Invoke-WtoBenchmark $root $root {}; throw 'Accepted stale log' }
    catch { if ($_.Exception.Message -ne 'No new benchmark log') { throw } }
    foreach ($bad in @('cancelled: simulation stopped','view 1 at 43','complete')) {
        try {
            Invoke-WtoBenchmark $root $root { [IO.File]::AppendAllLines($journal,[string[]]($route -replace 'view 2 at 43',$bad)) }
            throw 'Accepted invalid sequence'
        } catch { if ($_.Exception.Message -notlike 'Unexpected benchmark*') { throw } }
    }
    try {
        Invoke-WtoBenchmark $root $root { [IO.File]::AppendAllLines($journal,[string[]]($route -replace 'view 2 at 43','view 2 at 1')) }
        throw 'Accepted non-increasing clock'
    } catch { if ($_.Exception.Message -ne 'Benchmark time did not advance') { throw } }
    try {
        Invoke-WtoBenchmark $root $root { [IO.File]::AppendAllLines($journal,[string[]]($route -replace '518.23','265.66')) }
        throw 'Accepted wrong camera'
    } catch { if ($_.Exception.Message -notlike 'Incomplete benchmark*') { throw } }
    Invoke-WtoBenchmark $root $root {
        [IO.File]::AppendAllLines($journal, [string[]]$route)
        if (![IO.File]::ReadAllText($file).Contains('checkpoint = false, false, "12_01"')) { throw 'No checkpoint' }
    }
    if (Test-Path -LiteralPath $file) { throw 'Temporary script left behind' }
    try {
        Invoke-WtoBenchmark $root $root -Motion -Run { [IO.File]::AppendAllLines($journal,[string[]]$route) }
        throw 'Accepted stationary camera'
    } catch { if ($_.Exception.Message -notlike 'Incomplete benchmark*') { throw } }
    Invoke-WtoBenchmark $root $root -Motion -Run {
        $moving = @($route[0..3])
        foreach ($i in 0..2) {
            $moving += $route[4 + $i*3]
            $x, $y = if ($i -eq 1) { 518,139 } else { 266,506 }
            foreach ($m in 0,1) {
                $moving += "[wto.dll] camera: map=1 game_s=$(1+42*$i+21*$m) camera_x=$($x+80*$m-40) camera_y=$($y+40*$m-20)"
            }
        }
        $moving += $route[-1]
        [IO.File]::AppendAllLines($journal,[string[]]$moving)
    }
    $archive = Join-Path $root '000491131f61c54c42670aabf7071a68.sav'
    $copy = Join-Path $saves (Split-Path -Leaf $archive)
    [IO.File]::WriteAllText($archive, $expected.Replace('12_01','4_10').Replace('mission_xxx','mission3a'))
    $test = @($route[0..3] -replace '12_01','4_10')
    $test += '[wto.dll] air: manager 123 (map 1)'
    $test += '[wto.dll] bench: reload 4_10'
    $test += $route[3]
    $test += '[wto.dll] air: manager 456 (map 2)'
    $test += $route[4..6] -replace 'map=1','map=2'
    $test += $route[-1]
    foreach ($bad in @('manager 456','benchmark prompt')) {
        try {
            Invoke-WtoBenchmark $root $root -ArchiveSave 4_10 -ArchiveDir $root -Reload -Run {
                [IO.File]::AppendAllLines($journal,[string[]]($test -notmatch $bad))
            }
            throw 'Accepted missing reload'
        } catch { if ($_.Exception.Message -ne 'Unconfirmed reload') { throw } }
    }
    Invoke-WtoBenchmark $root $root -ArchiveSave 4_10 -ArchiveDir $root -Reload -Run {
        if (!(Test-Path -LiteralPath $copy)) { throw 'Missing archived save' }
        [IO.File]::AppendAllLines($journal,[string[]]$test)
    }
    if (Test-Path -LiteralPath $copy) { throw 'Archived copy left behind' }
    [IO.File]::WriteAllText($copy, 'independent')
    try {
        Invoke-WtoBenchmark $root $root -ArchiveSave 4_10 -ArchiveDir $root -Run {}
        throw 'Overwrote save'
    } catch [System.IO.IOException] {}
    if ([IO.File]::ReadAllText($copy) -ne 'independent') { throw 'Changed save lost' }
    try { Invoke-WtoBenchmark $root $root { throw 'launch failed' } }
    catch { if ($_.Exception.Message -ne 'launch failed') { throw } }
    if (Test-Path -LiteralPath $file) { throw 'Launch failure left script behind' }
    [IO.File]::WriteAllText($save, $expected.Replace('xxx','abc'))
    try { Invoke-WtoBenchmark $root $root {}; throw 'Accepted different save' }
    catch { if ($_.Exception.Message -notlike 'Expected mission*') { throw } }
    [IO.File]::WriteAllText($save, $expected)
    try { Invoke-WtoBenchmark $root $root { [IO.File]::AppendAllText($save,'changed') }; throw 'Missed save change' }
    catch { if ($_.Exception.Message -ne 'Checkpoint 12_01 changed') { throw } }
    Invoke-WtoBenchmark $root $root {
        [IO.File]::WriteAllText($file, 'independent')
        [IO.File]::AppendAllLines($journal, [string[]]$route)
    } 3>$null
    try { Invoke-WtoBenchmark $root $root {}; throw 'Overwrote script' }
    catch [System.IO.IOException] {}
    if ([IO.File]::ReadAllText($file) -ne 'independent') { throw 'Changed script lost' }
    Write-Host 'Benchmark launcher OK'
} finally {
    foreach ($path in @($file, $archive, $copy, $journal, $current, $save, $saves, $profileDir, $basis, $root)) {
        if ($path -and (Test-Path -LiteralPath $path)) { Remove-Item -LiteralPath $path -ErrorAction Stop }
    }
}
