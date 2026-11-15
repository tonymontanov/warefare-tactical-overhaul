# Deploys the mod into the installed game, keeping a backup of every vanilla file it overwrites.
#   deploy.ps1 -DryRun    show what would change, touch nothing
#   deploy.ps1            install mod files into the game
#   deploy.ps1 -Restore   put vanilla files back and remove files the mod added
#   deploy.ps1 -WithExe   also deploy bin\outrelease\warfare.exe (off by default)
#   deploy.ps1 -WithUserexec  also deploy basis\userexec.lua (debug autostart, off by default)
#   deploy.ps1 -Pull      copy files changed in the game folder (map editor) back into the repo; nothing goes to the game
#
# A file that was changed in the game folder after the last deploy (for example a map saved by the map
# editor, tools\editor\) is never overwritten: deploy warns and leaves it alone until it is pulled with -Pull.
# The state of the game after the last deploy is kept in <game>\_wto_vanilla\synced.tsv (path <TAB> MD5).
param(
    [string]$GameDir = 'D:\Games\Warfare',
    [switch]$DryRun,
    [switch]$Restore,
    [switch]$WithExe,
    [switch]$WithUserexec,
    [switch]$Pull
)

$ErrorActionPreference = 'Stop'
$ModDir    = Split-Path -Parent $PSScriptRoot
$BackupDir = Join-Path $GameDir '_wto_vanilla'
$Manifest  = Join-Path $BackupDir 'manifest.tsv'   # relative path <TAB> "replaced" | "added"
$SyncedFile = Join-Path $BackupDir 'synced.tsv'     # relative path <TAB> MD5 of the file in the game after the last deploy

if (-not (Test-Path (Join-Path $GameDir 'basis'))) { throw "Game not found at $GameDir" }

function Get-Hash([string]$path) { (Get-FileHash -Algorithm MD5 -LiteralPath $path).Hash }

function Read-Synced {
    $map = @{}
    if (Test-Path -LiteralPath $SyncedFile) {
        foreach ($line in [System.IO.File]::ReadAllLines($SyncedFile)) {
            if ($line) { $p = $line.Split("`t"); $map[$p[0]] = $p[1] }
        }
    }
    return $map
}

function Read-Manifest {
    $map = @{}
    if (Test-Path -LiteralPath $Manifest) {
        foreach ($line in [System.IO.File]::ReadAllLines($Manifest)) {
            if ($line) { $p = $line.Split("`t"); $map[$p[0]] = $p[1] }
        }
    }
    return $map
}

function Write-Manifest($map) {
    $lines = $map.Keys | Sort-Object | ForEach-Object { "$_`t$($map[$_])" }
    [System.IO.File]::WriteAllLines($Manifest, [string[]]$lines)
}

if ($Restore) {
    $map = Read-Manifest
    if ($map.Count -eq 0) { Write-Host 'Nothing to restore: manifest is empty.'; return }
    foreach ($rel in ($map.Keys | Sort-Object)) {
        $target = Join-Path $GameDir $rel
        if ($map[$rel] -eq 'replaced') {
            Write-Host "restore  $rel"
            if (-not $DryRun) { Copy-Item -LiteralPath (Join-Path $BackupDir $rel) -Destination $target -Force }
        } else {
            Write-Host "remove   $rel"
            if (-not $DryRun -and (Test-Path -LiteralPath $target)) { Remove-Item -LiteralPath $target -Force -Confirm:$false }
        }
    }
    if (-not $DryRun) {
        Remove-Item -LiteralPath $Manifest -Force -Confirm:$false
        if (Test-Path -LiteralPath $SyncedFile) { Remove-Item -LiteralPath $SyncedFile -Force -Confirm:$false }
    }
    Write-Host "Restored $($map.Count) files. Backup folder kept: $BackupDir"
    return
}

# Files that live in the repo but must never reach the game:
# backups, copies of originals (non-ASCII names), image sources, notes.
function Test-Skip([string]$rel) {
    if ($rel -match '\.bak_|_original\.|\.pdn$|README_EDIT\.txt$') { return $true }
    if ($rel -match '[^\x00-\x7F]') { return $true }
    if ($rel -ieq 'basis\userexec.lua' -and -not $WithUserexec) { return $true }
    return $false
}

$sources = @(Get-ChildItem -LiteralPath (Join-Path $ModDir 'basis') -Recurse -File)
if ($WithExe) { $sources += Get-Item -LiteralPath (Join-Path $ModDir 'bin\outrelease\warfare.exe') }

$map = Read-Manifest
$synced = Read-Synced
$copied = 0; $same = 0; $skipped = 0; $pulled = 0
$changedInGame = @()

foreach ($file in $sources) {
    $rel = $file.FullName.Substring($ModDir.Length + 1)
    if (Test-Skip $rel) { $skipped++; continue }

    $target = Join-Path $GameDir $rel
    $exists = Test-Path -LiteralPath $target
    $srcHash = Get-Hash $file.FullName
    if ($exists) {
        $tgtHash = Get-Hash $target
        if ($tgtHash -eq $srcHash) { $synced[$rel] = $srcHash; $same++; continue }

        # Changed in the game folder after the last deploy (map editor): never overwrite it.
        if ($synced.ContainsKey($rel) -and $synced[$rel] -ne $tgtHash) {
            if ($Pull) {
                Write-Host "pulled   $rel"
                if (-not $DryRun) {
                    Copy-Item -LiteralPath $target -Destination $file.FullName -Force
                    $synced[$rel] = $tgtHash
                }
                $pulled++
            } else {
                $changedInGame += $rel
            }
            continue
        }
    }
    if ($Pull) { continue }    # -Pull copies nothing into the game

    # First time we touch this file: remember whether it was vanilla or new.
    if (-not $map.ContainsKey($rel)) {
        if ($exists) {
            $backup = Join-Path $BackupDir $rel
            if (-not $DryRun) {
                New-Item -ItemType Directory -Force -Path (Split-Path -Parent $backup) | Out-Null
                Copy-Item -LiteralPath $target -Destination $backup -Force
            }
            $map[$rel] = 'replaced'
        } else {
            $map[$rel] = 'added'
        }
    }

    Write-Host ("{0,-8} {1}" -f $map[$rel], $rel)
    if (-not $DryRun) {
        New-Item -ItemType Directory -Force -Path (Split-Path -Parent $target) | Out-Null
        Copy-Item -LiteralPath $file.FullName -Destination $target -Force
        $synced[$rel] = $srcHash
    }
    $copied++
}

if (-not $DryRun) {
    New-Item -ItemType Directory -Force -Path $BackupDir | Out-Null
    Write-Manifest $map
    $lines = $synced.Keys | Sort-Object | ForEach-Object { "$_`t$($synced[$_])" }
    [System.IO.File]::WriteAllLines($SyncedFile, [string[]]@($lines))
}

$mode = if ($DryRun) { 'DRY RUN - nothing was changed' } else { 'done' }
if ($Pull) {
    Write-Host "Pull ${mode}: $pulled copied from the game into the repo, $same already identical."
    return
}
Write-Host "Deploy ${mode}: $copied to copy, $same already identical, $skipped skipped (backups and notes)."
if ($changedInGame.Count -gt 0) {
    Write-Warning ("{0} file(s) were changed in the game folder after the last deploy (map editor?) and were NOT overwritten:" -f $changedInGame.Count)
    $changedInGame | ForEach-Object { Write-Warning "  $_" }
    Write-Warning 'Copy them into the repo with:  tools\deploy.ps1 -Pull   (or delete them in the game folder to get the repo version back).'
}
