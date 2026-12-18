# One-step "install the mod and play".
#
#   play.ps1            sync mod files into the game (only changed ones), apply the lua.dll patch, start the game
#   play.ps1 -NoLaunch  the same, but do not start the game
#   play.ps1 -DryRun    show what would be copied or patched; change nothing, start nothing
#
# Uses tools\deploy.ps1 -WithExe (vanilla files are backed up to <game>\_wto_vanilla\)
# and tools\native\install.ps1 (original lua.dll is kept in <game>\_wto_native\).
# The game must be started with the game root as the working directory; from any other
# directory the mod's warfare.exe hangs or crashes, so use this script instead of a plain shortcut.
param(
    [string]$GameDir = 'D:\Games\Warfare',
    [switch]$NoLaunch,
    [switch]$Easy,
    [ValidateSet('Default','Battle','Shadows','Models')]
    [string]$Graphics = 'Default',
    [switch]$ProfileBattle,
    [switch]$Benchmark,
    [switch]$Motion,
    [switch]$Reload,
    [switch]$BenchLight,
    [ValidateSet('4_10','8_09')][string]$ArchiveSave,
    [switch]$ExpandAffinity,
    [switch]$KeepAffinity,
    [switch]$DryRun,
    [string]$ThreadReporter,
    [string]$BenchmarkDll
)

$ErrorActionPreference = 'Stop'
if (!$Benchmark -and ($Motion -or $Reload -or $BenchLight -or $ArchiveSave)) {
    throw 'Test options require -Benchmark'
}
if ($ThreadReporter -and !$Benchmark) { throw "Thread reporter requires a benchmark" }
if ($ArchiveSave -and $Motion) { throw 'Motion route requires 12_01' }
if ($ExpandAffinity -or $Benchmark) { $ProfileBattle = $true }
$Deploy  = Join-Path $PSScriptRoot '..\deploy.ps1'
$Install = Join-Path $PSScriptRoot 'install.ps1'
$Exe     = Join-Path $GameDir 'bin\outrelease\warfare.exe'

if (Get-Process -Name 'warfare' -ErrorAction SilentlyContinue) {
    throw 'The game is already running. Close it first: its files cannot be updated while it runs.'
}

# Fail before deploying game data if the native part cannot be installed.
if ($BenchmarkDll -and !$Benchmark) { throw 'BenchmarkDll requires -Benchmark' }
$WtoSrc = $BenchmarkDll
if (!$WtoSrc) { $WtoSrc = Join-Path $PSScriptRoot '..\..\bin\outrelease\wto.dll' }
if (-not (Test-Path -LiteralPath $WtoSrc -PathType Leaf)) {
    throw "Missing wto.dll: $WtoSrc. Run tools\native\build.ps1 first."
}
if (-not $DryRun) {
    Write-Host '--- native preflight'
    & $Install -GameDir $GameDir -WtoSrc $WtoSrc -DryRun
}

Write-Host '--- mod files'
& $Deploy -GameDir $GameDir -WithExe -DryRun:$DryRun -Easy:$Easy

Write-Host '--- native part'
if ($DryRun) { & $Install -GameDir $GameDir -WtoSrc $WtoSrc -DryRun } else { & $Install -GameDir $GameDir -WtoSrc $WtoSrc }

if ($DryRun -or $NoLaunch) { return }

Write-Host '--- starting the game'
. (Join-Path $PSScriptRoot 'graphics.ps1')
$profiles = Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'Warfare\profiles'
. (Join-Path $PSScriptRoot 'hardware.ps1')
function Start-WtoSession {
    if ($Benchmark) {
        . (Join-Path $PSScriptRoot 'benchmark.ps1')
        $route = @{Motion=$Motion; Reload=$Reload}
        if ($ArchiveSave) { $route.ArchiveSave = $ArchiveSave }
        Invoke-WtoBenchmark $GameDir $profiles { Start-WtoProcess } @route
    } else { Start-WtoProcess }
}
function Start-WtoProcess {
    $options = @{}
    if ($Benchmark) { $options.ArgumentList = '--wtobench' }
    $previousLight = $env:WTO_BENCH_LIGHT
    $previousKeep = $env:WTO_KEEP_AFFINITY
    $keepMask = $KeepAffinity -or $previousKeep -eq '1'
    try {
        if ($BenchLight) { $env:WTO_BENCH_LIGHT = '1' }
        if ($keepMask) { $env:WTO_KEEP_AFFINITY = '1' }
        $gameProcess = Start-Process -FilePath $Exe -WorkingDirectory $GameDir -PassThru -WindowStyle Normal @options
    } finally {
        if ($BenchLight) { $env:WTO_BENCH_LIGHT = $previousLight }
        if ($keepMask) { $env:WTO_KEEP_AFFINITY = $previousKeep }
    }
    $observer=$null
    try {
        if ($ThreadReporter) {
            try {
                $observer=Start-Process -FilePath $ThreadReporter -WorkingDirectory $GameDir -ArgumentList @("--threads",$gameProcess.Id) -PassThru -WindowStyle Hidden
            } catch { Write-Warning $_ }
        }
        if (!$keepMask) {
            try { Initialize-WtoAffinity $gameProcess ([Diagnostics.Process]::GetCurrentProcess().ProcessorAffinity.ToInt64()) }
            catch { Write-Warning $_ }
        }
        if ($ProfileBattle) {
            Watch-WtoHardware $gameProcess (Join-Path $GameDir 'wto_hardware.log') $Graphics
        }
    } catch { Write-Warning $_ }
    finally {
        if ($ProfileBattle -or $Graphics -ne 'Default') { $gameProcess.WaitForExit() }
        if ($observer) {
            $observer.WaitForExit()
            if ($observer.ExitCode) { Write-Warning "Thread profile incomplete" }
            $observer.Dispose()
        }
        if ($Benchmark -and $gameProcess.ExitCode -ne 0) {
            $failure = "Warfare PID $($gameProcess.Id) exit code $($gameProcess.ExitCode). Check Windows application events."
            $gameProcess.Dispose()
            throw $failure
        }
        $gameProcess.Dispose()
    }
}
if ($Graphics -eq 'Default' -and !(Test-Path -Path "$profiles\*\gameoptions.xml.wto-session")) {
    Start-WtoSession
} else {
    if (Get-Process -Name warfare -ErrorAction SilentlyContinue) { throw 'Warfare is running' }
    Invoke-WtoGraphics $profiles $Graphics {
        Write-Host "Graphics: $Graphics. Keep this window open until the game exits."
        Start-WtoSession
    }
}
