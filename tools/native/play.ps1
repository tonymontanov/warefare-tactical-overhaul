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
    [switch]$DryRun
)

$ErrorActionPreference = 'Stop'
$Deploy  = Join-Path $PSScriptRoot '..\deploy.ps1'
$Install = Join-Path $PSScriptRoot 'install.ps1'
$Exe     = Join-Path $GameDir 'bin\outrelease\warfare.exe'

if (Get-Process -Name 'warfare' -ErrorAction SilentlyContinue) {
    throw 'The game is already running. Close it first: its files cannot be updated while it runs.'
}

# Fail before deploying game data if the native part cannot be installed.
$WtoSrc = Join-Path $PSScriptRoot '..\..\bin\outrelease\wto.dll'
if (-not (Test-Path -LiteralPath $WtoSrc -PathType Leaf)) {
    throw "Missing wto.dll: $WtoSrc. Run tools\native\build.ps1 first."
}
if (-not $DryRun) {
    Write-Host '--- native preflight'
    & $Install -GameDir $GameDir -DryRun
}

Write-Host '--- mod files'
& $Deploy -GameDir $GameDir -WithExe -DryRun:$DryRun -Easy:$Easy

Write-Host '--- native part'
if ($DryRun) { & $Install -GameDir $GameDir -DryRun } else { & $Install -GameDir $GameDir }

if ($DryRun -or $NoLaunch) { return }

Write-Host '--- starting the game'
Start-Process -FilePath $Exe -WorkingDirectory $GameDir
