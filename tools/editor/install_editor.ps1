# Installs the official Warfare map editor (SDK v1.0.14.0, 2008) into the game from the archive next to this script.
#   install_editor.ps1 -DryRun   show what would be installed, change nothing
#   install_editor.ps1           install (again: files of an earlier install are replaced)
#   install_editor.ps1 -Remove   remove exactly the files this script installed
#
# What the archive holds: README_FIRST!!!.txt, warfare_editor.rar and four manuals (.doc, names in code page 866).
# The .rar uses RAR 2.9 filters, which the tar of Windows cannot unpack: UnRAR (WinRAR) or 7-Zip is needed.
#
# What is installed, as README_FIRST says:
#   bin\release2\        a complete copy of the engine with warfare_editor.exe and warfare_lbox.exe. It does not touch
#                        bin\outrelease, where the mod keeps its warfare.exe, wto.dll and the patched lua.dll.
#   warfare_editor.bat, warfare_lbox.bat   launchers in the game root (start them from there: the engine needs the
#                        game root as the working directory).
#   editor_docs\         the manuals.
# Not installed: the other launchers of the archive point to folders it does not have (bin\release, bin\uiscripteditor,
# utils\), and the cook_*.cmd scripts rebuild game data.
#
# The editor reads and writes the data in <game>\basis. Maps saved there are protected from tools\deploy.ps1
# (a file changed in the game after the last deploy is not overwritten); copy them into the repo with deploy.ps1 -Pull.
# The list of installed files is kept in <game>\_wto_editor.txt.
param(
    [string]$GameDir = 'D:\Games\Warfare',
    [string]$UnRar = '',
    [switch]$DryRun,
    [switch]$Remove
)

$ErrorActionPreference = 'Stop'
$Archive  = Join-Path $PSScriptRoot 'Warfare_Map_Editor_v1.0.14.0.zip'
$ListFile = Join-Path $GameDir '_wto_editor.txt'

if (-not (Test-Path (Join-Path $GameDir 'basis'))) { throw "Game not found at $GameDir" }
if (Get-Process -Name 'warfare', 'warfare_editor', 'warfare_lbox' -ErrorAction SilentlyContinue) {
    throw 'The game or the editor is running. Close it first: its files cannot be replaced while it runs.'
}

function Read-List {
    if (Test-Path -LiteralPath $ListFile) { return @([System.IO.File]::ReadAllLines($ListFile, [System.Text.Encoding]::UTF8) | Where-Object { $_ }) }
    return @()
}

if ($Remove) {
    $list = Read-List
    if ($list.Count -eq 0) { Write-Host 'Nothing to remove: the editor was not installed by this script.'; return }
    foreach ($rel in $list) {
        $target = Join-Path $GameDir $rel
        if (Test-Path -LiteralPath $target) {
            if (-not $DryRun) { Remove-Item -LiteralPath $target -Force -Confirm:$false }
        }
    }
    # folders left empty
    foreach ($dir in @('bin\release2', 'editor_docs')) {
        $path = Join-Path $GameDir $dir
        if ((Test-Path -LiteralPath $path) -and -not (Get-ChildItem -LiteralPath $path -Recurse -File)) {
            if (-not $DryRun) { Remove-Item -LiteralPath $path -Recurse -Force -Confirm:$false }
        }
    }
    if (-not $DryRun) { Remove-Item -LiteralPath $ListFile -Force -Confirm:$false }
    $mode = if ($DryRun) { 'DRY RUN - nothing was changed' } else { 'done' }
    Write-Host "Remove ${mode}: $($list.Count) files."
    return
}

if (-not (Test-Path -LiteralPath $Archive)) { throw "Archive not found: $Archive" }

if (-not $UnRar) {
    $candidates = @(
        'D:\Programs\WinRAR\UnRAR.exe',
        (Join-Path $env:ProgramFiles 'WinRAR\UnRAR.exe'),
        (Join-Path ${env:ProgramFiles(x86)} 'WinRAR\UnRAR.exe'),
        (Join-Path $env:ProgramFiles '7-Zip\7z.exe')
    )
    $UnRar = $candidates | Where-Object { $_ -and (Test-Path -LiteralPath $_) } | Select-Object -First 1
    if (-not $UnRar) { throw 'UnRAR.exe (WinRAR) or 7z.exe (7-Zip) not found. Pass its path: -UnRar <path>' }
}

$temp = Join-Path $env:TEMP ('wto_editor_' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Force -Path $temp | Out-Null
# TEMP may be a short 8.3 path (C:\Users\ABCD~1\...), while Get-ChildItem returns long names: use the long form
$temp = (Get-Item -LiteralPath $temp).FullName
try {
    # 1. the .rar and the manuals from the .zip
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $zip = [System.IO.Compression.ZipFile]::Open($Archive, 'Read', [System.Text.Encoding]::GetEncoding(866))
    $docs = @()
    try {
        foreach ($entry in $zip.Entries) {
            if ($entry.Name -ieq 'warfare_editor.rar' -or $entry.Name -like '*.doc') {
                [System.IO.Compression.ZipFileExtensions]::ExtractToFile($entry, (Join-Path $temp $entry.Name), $true)
                if ($entry.Name -like '*.doc') { $docs += $entry.Name }
            }
        }
    } finally { $zip.Dispose() }

    # 2. unpack the .rar
    $rar = Join-Path $temp 'warfare_editor.rar'
    $out = Join-Path $temp 'rar'
    New-Item -ItemType Directory -Force -Path $out | Out-Null
    if ((Split-Path -Leaf $UnRar) -ieq '7z.exe') { & $UnRar x -y "-o$out" $rar | Out-Null }
    else { & $UnRar x -o+ -inul $rar ($out + '\') }
    if ($LASTEXITCODE -ne 0) { throw "Unpacking failed: $UnRar returned $LASTEXITCODE" }
    $root = Join-Path $out 'warfare_editor'
    $release2 = Join-Path $root 'bin\release2'
    if (-not (Test-Path -LiteralPath (Join-Path $release2 'warfare_editor.exe'))) { throw 'Unexpected archive: bin\release2\warfare_editor.exe is missing.' }

    # 3. what goes where (relative path in the game -> source)
    $plan = [ordered]@{}
    foreach ($file in Get-ChildItem -LiteralPath $release2 -Recurse -File) {
        $plan['bin\release2\' + $file.FullName.Substring($release2.Length + 1)] = $file.FullName
    }
    foreach ($name in @('warfare_editor.bat', 'warfare_lbox.bat')) { $plan[$name] = Join-Path $root $name }
    foreach ($name in $docs) { $plan['editor_docs\' + $name] = Join-Path $temp $name }

    # 4. never overwrite a file this script did not install
    $old = Read-List
    $foreign = @($plan.Keys | Where-Object { (Test-Path -LiteralPath (Join-Path $GameDir $_)) -and ($old -notcontains $_) })
    if ($foreign.Count -gt 0) {
        $foreign | Select-Object -First 10 | ForEach-Object { Write-Warning "exists and was not installed by this script: $_" }
        throw "$($foreign.Count) file(s) of the editor already exist in the game. Nothing was changed."
    }

    # 5. copy
    $bytes = 0
    foreach ($rel in $plan.Keys) {
        $target = Join-Path $GameDir $rel
        $bytes += (Get-Item -LiteralPath $plan[$rel]).Length
        if (-not $DryRun) {
            New-Item -ItemType Directory -Force -Path (Split-Path -Parent $target) | Out-Null
            Copy-Item -LiteralPath $plan[$rel] -Destination $target -Force
        }
    }
    if (-not $DryRun) {
        # files of an earlier install that this version does not have
        foreach ($rel in $old) {
            if (-not $plan.Contains($rel)) {
                $target = Join-Path $GameDir $rel
                if (Test-Path -LiteralPath $target) { Remove-Item -LiteralPath $target -Force -Confirm:$false }
            }
        }
        [System.IO.File]::WriteAllLines($ListFile, [string[]]@($plan.Keys), [System.Text.Encoding]::UTF8)
    }

    $mode = if ($DryRun) { 'DRY RUN - nothing was changed' } else { 'done' }
    Write-Host ("Editor install {0}: {1} files, {2:N0} MB into {3}" -f $mode, $plan.Count, ($bytes / 1MB), $GameDir)
    Write-Host '  bin\release2\ (engine copy with the editor), warfare_editor.bat, warfare_lbox.bat, editor_docs\ (manuals)'
    Write-Host '  Start the editor with warfare_editor.bat in the game folder.'
} finally {
    Remove-Item -LiteralPath $temp -Recurse -Force -Confirm:$false -ErrorAction SilentlyContinue
}
