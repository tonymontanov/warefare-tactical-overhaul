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
        if (![IO.File]::ReadAllText($file).Contains('game.loadSavedGame("12_01")')) { throw 'No checkpoint' }
    }
    if (Test-Path -LiteralPath $file) { throw 'Temporary script left behind' }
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
    foreach ($path in @($file, $journal, $current, $save, $saves, $profileDir, $basis, $root)) {
        if (Test-Path -LiteralPath $path) { Remove-Item -LiteralPath $path -ErrorAction Stop }
    }
}
