# Tests are offline unless the user explicitly selects the game suite.
param(
    [string]$Zig='D:\Games\_wto_tools\zig14\ziglang\zig.exe',
    [string]$GameDir='D:\Games\Warfare',
    [switch]$RunBenchmarks,
    [switch]$ProfileThreads,
    [switch]$ReportOnly,
    [string]$CompareDir,
    [string]$Report,
    [switch]$Views,
    [switch]$PacingAndPhases,
    [switch]$Battle
)
$ErrorActionPreference='Stop'
if ($CompareDir -or $Report -or $Views -or $PacingAndPhases) { $ReportOnly=$true }
if ($Battle -and !$ReportOnly) { throw 'Use -Battle with -ReportOnly' }
if ($RunBenchmarks -and $ReportOnly) { throw 'Choose either a new run or the existing log' }
if ($ProfileThreads -and !$RunBenchmarks) { throw 'Thread profiling requires a benchmark run' }
$dir=Join-Path $env:TEMP ('wto-report-'+[guid]::NewGuid().ToString('N'))
[void][IO.Directory]::CreateDirectory($dir)
$exe=Join-Path $dir 'report.exe'
$log=Join-Path $GameDir 'wto_log.txt'
$source=Join-Path $PSScriptRoot 'battle_report.cpp'
if (!$RunBenchmarks -and !$ReportOnly) { $source=Join-Path $PSScriptRoot '..\tests\battle_report.cpp' }
try {
    & $Zig c++ -std=c++17 -O2 -Wall -fno-exceptions -fno-rtti $source -ladvapi32 -lshell32 -o $exe
    if ($LASTEXITCODE) { throw 'C++ report build failed' }
    if (!$RunBenchmarks) {
        if ($CompareDir) { & $exe --compare $CompareDir }
        elseif ($PacingAndPhases) {
            & $exe --report $GameDir --pacing
            if ($LASTEXITCODE) { throw 'Incomplete pacing' }
            & $exe --report $GameDir --phases
        }
        elseif ($Report -or $Views) {
            $options=@()
            if ($Views) { $options+='--views' }
            if ($Report -and $Report -ne 'windows') { $options+="--$Report" }
            & $exe --report $GameDir @options
        }
        elseif ($Battle) { & $exe $log --battle }
        elseif ($ReportOnly) { & $exe $log } else { & $exe }
        if ($LASTEXITCODE) { throw 'C++ report check failed' }
        return
    }
    if (Get-ChildItem Env: | Where-Object Name -Match '^WTO_(KEEP_|TEST_|BENCH_LIGHT)') {
        throw 'Clear WTO_KEEP_*, WTO_TEST_* and WTO_BENCH_LIGHT before comparison'
    }
    $routes=@(
        @{Name='12_01 static'; Key='static'; Options=@{BenchLight=$true}}
        @{Name='12_01 motion'; Key='motion'; Options=@{BenchLight=$true; Motion=$true}}
        @{Name='4_10 reload'; Key='4_10_reload'; Options=@{BenchLight=$true; ArchiveSave='4_10'; Reload=$true}}
        @{Name='8_09'; Key='8_09'; Options=@{BenchLight=$true; ArchiveSave='8_09'}}
        @{Name='8_09 reload'; Key='8_09_reload'; Options=@{BenchLight=$true; ArchiveSave='8_09'; Reload=$true}}
        @{Name='12_01 detailed, timing probes enabled'; Key='detailed'; Options=@{}}
    )
    foreach ($route in $routes) {
        $options=$route.Options
        if ($ProfileThreads) { $options.ThreadReporter=$exe }
        Write-Host $route.Name
        & (Join-Path $PSScriptRoot 'play.ps1') -GameDir $GameDir -Benchmark @options
        & $exe $log $route.Key
        if ($LASTEXITCODE) { throw "Incomplete report for $($route.Name)" }
    }
    Write-Host 'Completed all six routes.'
} finally {
    foreach ($file in 'report.exe','report.pdb','report.exe.obj','report.obj') {
        $path=Join-Path $dir $file
        if (Test-Path -LiteralPath $path) { Remove-Item -LiteralPath $path }
    }
    [IO.Directory]::Delete($dir)
}
