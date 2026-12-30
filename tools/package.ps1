#requires -Version 5.1
# Build the installer kit or a direct-copy archive from local game media.
param(
    [string]$OutputPath,
    [switch]$Manual,
    [string]$GameDir='D:\Games\Warfare'
)
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.IO.Compression.FileSystem
$root=Split-Path -Parent $PSScriptRoot
$readme=[IO.File]::ReadAllText("$root\README.md")
$prefix='WTO/'
$defaultName='WTO-local.zip'
if ($Manual) {
    if ($readme -notmatch '\A# Warfare Tactical Overhaul (\d+(?:\.\d+)+)\s') { throw 'Не найдена версия в README.md' }
    $defaultName="WTO-$($Matches[1])-manual.zip"
    $prefix=''
}
if (!$OutputPath) { $OutputPath=Join-Path $root ".wto-local\$defaultName" }
$OutputPath=[IO.Path]::GetFullPath($OutputPath)
[IO.Directory]::CreateDirectory((Split-Path -Parent $OutputPath)) | Out-Null
if (Test-Path -LiteralPath $OutputPath) { throw "Выберите свободное имя архива через -OutputPath. Уже существует $OutputPath" }

$files=@('bin\outrelease\warfare.exe','bin\outrelease\wto.dll')
if (!$Manual) {
    $files+=@('Install.cmd','Play_Tactical_Overhaul.cmd','Uninstall.cmd','Prerequisites.cmd','tools\setup.ps1','tools\deploy.ps1',
        'tools\native\play.ps1','tools\native\install.ps1','tools\native\hardware.ps1',
        'Prerequisites\README.md','Prerequisites\collect.ps1','Prerequisites\SHA256SUMS.txt',
        'docs\INSTALLATION.md','docs\development\RESIDUALS.md')
    foreach ($line in [IO.File]::ReadAllLines("$root\Prerequisites\SHA256SUMS.txt")) {
        $expected,$name=$line -split '  ',2
        $relative="Prerequisites\local\$name"
        if ((Get-FileHash -LiteralPath "$root\$relative").Hash -ne $expected) { throw "Проверьте $relative" }
        $files+=$relative
    }
}
$files+=foreach ($file in Get-ChildItem -LiteralPath "$root\basis" -File -Recurse) {
    $relative=$file.FullName.Substring($root.Length+1)
    if ($relative -eq 'basis\userexec.lua' -or $relative -match '\.bak_|_original\.|\.pdn$|README_EDIT\.txt$|[^\x00-\x7F]') { continue }
    $relative
}
$stage=Join-Path ([IO.Path]::GetTempPath()) ('wto-package-'+[guid]::NewGuid().ToString('N'))
$partial=$OutputPath+'.'+[guid]::NewGuid().ToString('N')+'.tmp'
try {
    if ($Manual) {
        # Only the temporary copy is patched. The installer checks both supported Lua images.
        $bin=Join-Path $stage 'bin\outrelease'
        [void][IO.Directory]::CreateDirectory($bin)
        Copy-Item -LiteralPath "$GameDir\bin\outrelease\lua.dll" -Destination $bin
        & "$PSScriptRoot\native\install.ps1" -GameDir $stage
        if ((Get-FileHash -LiteralPath "$bin\lua.dll" -Algorithm MD5).Hash -ne '91d015d88d5513f90cfe751efb055400') {
            throw 'Не удалось подготовить lua.dll'
        }
        $files+='bin\outrelease\lua.dll'
    }
    $archive=[IO.Compression.ZipFile]::Open($partial,'Create')
    try {
        foreach ($relative in $files) {
            $source=if ($relative -eq 'bin\outrelease\lua.dll') { "$stage\$relative" } else { "$root\$relative" }
            [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive,$source,$prefix+$relative.Replace('\','/'),'Fastest') | Out-Null
        }
        if ($Manual) {
            $entry=$archive.CreateEntry('Play_Tactical_Overhaul.cmd')
            $content=@"
@echo off
pushd "%~dp0" || exit /b 1
start "" "bin\outrelease\warfare.exe"
popd
"@
        } else {
            $entry=$archive.CreateEntry('WTO/README.md')
            $report=$readme.IndexOf('## Как сообщить об ошибке')
            $end=$readme.IndexOf('## Разработка')
            if ($report -lt 0 -or $end -le $report) { throw 'Проверьте заголовки README.md' }
            $content=$readme.Substring(0,$readme.IndexOf('## О моде'))
            # The installer does not include the repository's developer documentation.
            $content+=$readme.Substring($report,$end-$report).Replace('[известные проблемы](docs/KNOWN_ISSUES.md)','известные проблемы')
        }
        $writer=[IO.StreamWriter]::new($entry.Open())
        try { $writer.WriteLine($content) } finally { $writer.Dispose() }
    } finally { $archive.Dispose() }
    $archive=[IO.Compression.ZipFile]::OpenRead($partial)
    try {
        if ($archive.Entries.Count -ne ($files.Count+1)) { throw 'Неполный архив' }
        $count=$archive.Entries.Count
    } finally { $archive.Dispose() }
    [IO.File]::Move($partial,$OutputPath)
    Write-Host "Собрано $count файлов в $OutputPath"
} finally {
    if ([IO.File]::Exists($partial)) { [IO.File]::Delete($partial) }
    if ($Manual -and [IO.Directory]::Exists($stage)) {
        foreach ($path in 'bin\outrelease\lua.dll','bin\outrelease\wto.dll','_wto_native\lua.dll.orig') {
            $file=Join-Path $stage $path
            if ([IO.File]::Exists($file)) { [IO.File]::Delete($file) }
        }
        foreach ($dir in 'bin\outrelease','bin','_wto_native','.') {
            $path=Join-Path $stage $dir
            if ([IO.Directory]::Exists($path)) { [IO.Directory]::Delete($path) }
        }
    }
}
