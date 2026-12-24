#requires -Version 5.1
# Assemble a local install kit from the working tree and the user's game media.
param([string]$OutputPath=(Join-Path $PSScriptRoot '..\.wto-local\WTO-local.zip'))
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.IO.Compression.FileSystem
$root=Split-Path -Parent $PSScriptRoot
$OutputPath=[IO.Path]::GetFullPath($OutputPath)
[IO.Directory]::CreateDirectory((Split-Path -Parent $OutputPath)) | Out-Null
if (Test-Path -LiteralPath $OutputPath) { throw "Выберите свободное имя архива через -OutputPath. Уже существует $OutputPath" }
$files=@('Install.cmd','Play.cmd','Uninstall.cmd','Prerequisites.cmd','tools\setup.ps1','tools\deploy.ps1',
    'tools\native\play.ps1','tools\native\install.ps1','tools\native\hardware.ps1',
    'bin\outrelease\warfare.exe','bin\outrelease\wto.dll','Prerequisites\README.md','Prerequisites\collect.ps1',
    'Prerequisites\SHA256SUMS.txt','docs\INSTALLATION.md','docs\development\RESIDUALS.md')
foreach ($line in [IO.File]::ReadAllLines("$root\Prerequisites\SHA256SUMS.txt")) {
    $expected,$name=$line -split '  ',2
    $relative="Prerequisites\local\$name"
    if ((Get-FileHash -LiteralPath "$root\$relative").Hash -ne $expected) { throw "Проверьте $relative" }
    $files+=$relative
}
$files+=foreach ($file in Get-ChildItem -LiteralPath "$root\basis" -File -Recurse) {
    $relative=$file.FullName.Substring($root.Length+1)
    if ($relative -eq 'basis\userexec.lua' -or $relative -match '\.bak_|_original\.|\.pdn$|README_EDIT\.txt$|[^\x00-\x7F]') { continue }
    $relative
}
$archive=[IO.Compression.ZipFile]::Open($OutputPath,'Create')
try {
    foreach ($relative in $files) {
        [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive,"$root\$relative","WTO/"+$relative.Replace('\','/'),'Fastest') | Out-Null
    }
    $readme=[IO.File]::ReadAllText("$root\README.md")
    $writer=[IO.StreamWriter]::new($archive.CreateEntry('WTO/README.md').Open())
    try { $writer.Write($readme.Substring(0,$readme.IndexOf('## О моде'))) } finally { $writer.Dispose() }
} finally { $archive.Dispose() }
$archive=[IO.Compression.ZipFile]::OpenRead($OutputPath)
try {
    if ($archive.Entries.Count -ne ($files.Count+1)) { throw 'Неполный архив' }
    Write-Host "Собрано $($archive.Entries.Count) файлов в $OutputPath"
} finally { $archive.Dispose() }
