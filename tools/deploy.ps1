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
    [switch]$Easy,
    [switch]$ArchiveVoices,
    [switch]$Pull
)

$ErrorActionPreference = 'Stop'
$ModDir    = Split-Path -Parent $PSScriptRoot
$BackupDir = Join-Path $GameDir '_wto_vanilla'
$Manifest  = Join-Path $BackupDir 'manifest.tsv'   # relative path <TAB> "replaced" | "added"
$SyncedFile = Join-Path $BackupDir 'synced.tsv'     # relative path <TAB> MD5 of the file in the game after the last deploy

if (-not (Test-Path (Join-Path $GameDir 'basis'))) { throw "Game not found at $GameDir" }

function Get-Hash([string]$path) { (Get-FileHash -Algorithm MD5 -LiteralPath $path).Hash }

function Read-Index([string]$file, [string]$pattern) {
    $map = @{}
    if (Test-Path -LiteralPath $file) {
        foreach ($line in [System.IO.File]::ReadAllLines($file)) {
            if (!$line) { continue }
            $p = $line.Split([char]9)
            if ($p.Count -ne 2 -or !$p[0] -or $p[1] -notmatch $pattern -or $map.ContainsKey($p[0])) {
                throw "Invalid or duplicate entry in $file - $line"
            }
            $map[$p[0]] = $p[1]
        }
    }
    return $map
}

function Read-Synced { Read-Index $SyncedFile '^[0-9a-f]{32}$' }
function Read-Manifest { Read-Index $Manifest '^(added|replaced)$' }

function Write-Manifest($map) {
    $lines = $map.Keys | Sort-Object | ForEach-Object { "$_`t$($map[$_])" }
    [System.IO.File]::WriteAllLines($Manifest, [string[]]$lines)
}

# Only accept canonical, local paths created by this deployer. Reject junctions
# and symbolic links as well as lexical escapes from the game or backup tree.
function Assert-RestorePath([string]$base, [string]$relative) {
    $current = $base
    foreach ($segment in $relative.Split([char]92)) {
        if (!$segment -or $segment -match '[\x00-\x1f/:*?"<>|]|[. ]$|^(con|prn|aux|nul|com\d|lpt\d)(\.|$)') {
            throw "Unsafe path in restore metadata: $relative"
        }
        $current = Join-Path $current $segment
        $item = Get-Item -LiteralPath $current -Force -ErrorAction SilentlyContinue
        if ($item -and ($item.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
            throw "Restore path crosses a link: $current"
        }
    }
}

if ($ArchiveVoices) {
    # ru_sso_01 is active again: the PMC profile uses the original SW clips.
    if ($Restore -or $Pull -or $Easy -or $WithExe -or $WithUserexec) { throw 'Run -ArchiveVoices separately.' }
    if (Get-Process warfare,warfare_editor -ErrorAction SilentlyContinue) { throw 'Close Warfare and the editor.' }
    $map = Read-Manifest
    $synced = Read-Synced
    $archive = '_wto_vanilla\retired_voices'
    Assert-RestorePath $GameDir $archive
    foreach ($base in $ModDir,$GameDir) {
        $table = Join-Path $base 'basis\scripts\species\voices.xml'
        if ([IO.File]::ReadAllText($table) -match 'voices[/\\](ru_sso_02|us_pmc|us_pathfinders)[/\\]') {
            throw "Voice set still used in $table"
        }
    }
    $plan = foreach ($name in 'ru_sso_02','us_pmc','us_pathfinders') {
        $relative = "basis\sounds\voices\$name"
        Assert-RestorePath $GameDir $relative
        $folder = Join-Path $GameDir $relative
        if (!(Test-Path -LiteralPath $folder)) { continue }
        $destination = Join-Path $GameDir "$archive\$name"
        if (Test-Path -LiteralPath $destination) { throw "Archive already exists: $destination" }
        foreach ($file in Get-ChildItem -LiteralPath $folder -Force) {
            $rel = "$relative\$($file.Name)"
            Assert-RestorePath $GameDir $rel
            if ($file.PSIsContainer -or $file.Extension -ne '.wav' -or
                $map[$rel] -ne 'added' -or $synced[$rel] -ne (Get-Hash $file.FullName)) {
                throw "Unexpected or modified voice file: $rel"
            }
        }
        [pscustomobject]@{ Source=$folder; Destination=$destination }
    }
    foreach ($item in $plan) {
        Write-Host "Archive $($item.Source) -> $($item.Destination)"
        if (!$DryRun) {
            New-Item -ItemType Directory -Force -Path (Split-Path -Parent $item.Destination) | Out-Null
            Move-Item -LiteralPath $item.Source -Destination $item.Destination
        }
    }
    return
}

if ($Restore) {
    if ($Pull) { throw 'Cannot combine -Pull and -Restore.' }
    Assert-RestorePath $GameDir '_wto_vanilla\manifest.tsv'
    Assert-RestorePath $GameDir '_wto_vanilla\synced.tsv'
    $map = Read-Manifest
    if ($map.Count -eq 0) { Write-Host 'Nothing to restore: manifest is empty.'; return }
    $synced = Read-Synced
    # Validate the entire plan before the first overwrite or removal.
    foreach ($rel in $map.Keys) {
        if ($rel -notmatch '^basis\\' -and $rel -ine 'bin\outrelease\warfare.exe') {
            throw "Unexpected restore path: $rel"
        }
        Assert-RestorePath $GameDir $rel
        $target = Join-Path $GameDir $rel
        if ($map[$rel] -eq 'replaced') {
            Assert-RestorePath $BackupDir $rel
            $backup = Join-Path $BackupDir $rel
            if (!(Test-Path -LiteralPath $backup -PathType Leaf)) { throw "Missing backup: $backup" }
            if (!(Test-Path -LiteralPath $target -PathType Leaf)) { throw "Missing game file: $target" }
        }
        if (!(Test-Path -LiteralPath $target)) { continue }
        if (!$synced.ContainsKey($rel)) { throw "No recorded hash for $rel. Restore cancelled." }
        if (!(Test-Path -LiteralPath $target -PathType Leaf) -or (Get-Hash $target) -ne $synced[$rel]) {
            throw "Changed game file: $rel. Restore cancelled to protect local edits."
        }
    }
    $untracked = @($synced.Keys | Where-Object { !$map.ContainsKey($_) })
    if ($untracked.Count) {
        Write-Warning "$($untracked.Count) synced files have no manifest entry and will be left untouched."
    }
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
    if ($DryRun) { Write-Host "DRY RUN - checked $($map.Count) entries; nothing changed." }
    else { Write-Host "Restored $($map.Count) files. Backup folder kept: $BackupDir" }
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

# The 2008 UI has two working buttons. This launch profile changes the first
# slot only. Hash the installed bytes so toggling the profile is reversible.
$profile = @{}
if ($Easy) {
    if ($Pull) { throw 'Do not combine -Easy and -Pull.' }
    $utf8 = [Text.UTF8Encoding]::new($false,$true)
    foreach ($key in 'basis\scripts\difficulty_modes.xml','basis\locale\strres.xml') {
        $original = $utf8.GetString([IO.File]::ReadAllBytes((Join-Path $ModDir $key)))
        if ($key -like '*difficulty_modes.xml') {
            $row = [regex]::Match($original,'(?s)<Row>\s*<Cell><Data ss:Type="String">easy</Data>.*?</Row>')
            if ([regex]::Matches($row.Value,'>0\.5<').Count -ne 2) { throw 'Unexpected difficulty table' }
            $content = $original.Replace($row.Value,$row.Value.Replace('>0.5<','>0.25<'))
        } else {
            $label = -join [char[]](0x41b,0x451,0x433,0x43a,0x430,0x44f)
            $pattern = '(>options_difficulty_easy</Data></Cell>\s*<Cell[^>]*><Data[^>]*>)[^<]+'
            if ([regex]::Matches($original,$pattern).Count -ne 1) { throw 'Unexpected difficulty label' }
            $content = $original -creplace $pattern,('$1' + $label)
        }
        $profile[$key] = $utf8.GetBytes($content)
    }
}

foreach ($file in $sources) {
    $rel = $file.FullName.Substring($ModDir.Length + 1)
    if (Test-Skip $rel) { $skipped++; continue }

    $target = Join-Path $GameDir $rel
    $exists = Test-Path -LiteralPath $target
    if ($profile.ContainsKey($rel)) {
        $stream = [IO.MemoryStream]::new($profile[$rel])
        try { $srcHash = (Get-FileHash -InputStream $stream -Algorithm MD5).Hash }
        finally { $stream.Dispose() }
    } else { $srcHash = Get-Hash $file.FullName }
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
        if ($profile.ContainsKey($rel)) { [IO.File]::WriteAllBytes($target,$profile[$rel]) }
        else { Copy-Item -LiteralPath $file.FullName -Destination $target -Force }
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
    Write-Warning 'Review editor changes with tools\deploy.ps1 -Pull -DryRun. Only pull after testing the maps and reviewing the entire list.'
}
