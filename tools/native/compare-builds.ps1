# Run the same 12_01 benchmark twice per build, in reverse order on the second pass.
param(
    [string]$GameDir = 'D:\Games\Warfare',
    [string]$OutputDir = (Join-Path $env:LOCALAPPDATA ("WTO\benchmarks\" + (Get-Date -Format 'yyyyMMdd-HHmmss')))
)
$ErrorActionPreference = 'Stop'
$OutputDir = [IO.Path]::GetFullPath($OutputDir)
$play = Join-Path $PSScriptRoot 'play.ps1'
$normal = Join-Path $PSScriptRoot '..\..\bin\outrelease\wto.dll'
$installed = Join-Path $GameDir 'bin\outrelease\wto.dll'
$log = Join-Path $GameDir 'wto_log.txt'
$profiles = Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'Warfare\profiles'
$profile = [IO.File]::ReadAllText((Join-Path $profiles 'current'))
if ($profile -cnotmatch '\A[0-9a-fA-F]{32}\z') { throw 'Unknown profile' }
$save = Join-Path $profiles "$profile\saves\8cfc4578ae87e8dcf6e0831aaf595317.sav"
$options = Join-Path $profiles "$profile\gameoptions.xml"

function Get-WtoRenderSettings {
    $xml = [xml][IO.File]::ReadAllText($options)
    $settings = [ordered]@{}
    foreach ($node in $xml.GameOptions.ChildNodes) {
        if ($node.Name -like 'render.*' -or $node.Name -eq 'game.gameDifficulty') {
            $settings[$node.Name] = $node.InnerText
        }
    }
    if (!$settings['render.mode.width']) { throw 'Unknown graphics settings' }
    return $settings
}

function Save-WtoSessionLog([long]$Offset, [string]$Path) {
    $inputLog = [IO.File]::OpenRead($log)
    try {
        if ($inputLog.Length -le $Offset) { throw 'Missing session log' }
        $inputLog.Position = $Offset
        $outputLog = [IO.File]::Open($Path,[IO.FileMode]::CreateNew)
        try { $inputLog.CopyTo($outputLog) } finally { $outputLog.Dispose() }
    } finally { $inputLog.Dispose() }
}

function Get-WtoSha([string]$Path) {
    return (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash
}

if (Get-Process warfare -ErrorAction SilentlyContinue) { throw 'Warfare is running' }
if (Get-ChildItem Env: | Where-Object Name -Match '^WTO_(KEEP_|TEST_)') { throw 'Unset WTO_KEEP_* and WTO_TEST_* for comparison' }
if (Test-Path "$options.wto-session") { throw 'Unfinished graphics session' }
$python = (Get-Command python.exe).Source
$normalHash = Get-WtoSha $normal
if ((Get-WtoSha $installed) -ne $normalHash) { throw 'Install the normal build with play.ps1 -NoLaunch first' }
$settings = Get-WtoRenderSettings
$saveHash = Get-WtoSha $save
$routeHash = Get-WtoSha (Join-Path $PSScriptRoot 'benchmark.lua')
& (Join-Path $PSScriptRoot 'build-pair.ps1') -OutputDir $OutputDir -GameDir $GameDir
$manifest = Get-Content -Raw -Encoding UTF8 (Join-Path $OutputDir 'manifest.json') | ConvertFrom-Json
$order = @('CPP','C','C','CPP')
$parameters = [ordered]@{
    order=$order; checkpoint='12_01'; saveSha256=$saveHash; routeSha256=$routeHash
    graphics='Default'; settings=$settings; benchLight=$true; motion=$false
    normalSha256=$normalHash; exeSha256=(Get-WtoSha (Join-Path $GameDir 'bin\outrelease\warfare.exe'))
}
$parameters | ConvertTo-Json -Depth 4 | Set-Content (Join-Path $OutputDir 'session.json') -Encoding UTF8
Write-Host "Results: $OutputDir"
try {
    for ($i=0; $i -lt $order.Count; $i++) {
        $key = $order[$i]
        $dll = Join-Path $OutputDir "$key.dll"
        $expected = $manifest.variants.$key.sha256
        if ((Get-WtoSha $dll) -ne $expected) { throw "Build hash mismatch: $key" }
        if ([IO.File]::ReadAllText((Join-Path $profiles 'current')) -cne $profile -or
            (Get-WtoSha $save) -ne $saveHash -or
            (Get-WtoSha (Join-Path $PSScriptRoot 'benchmark.lua')) -ne $routeHash -or
            (Get-WtoRenderSettings | ConvertTo-Json -Compress) -cne ($settings | ConvertTo-Json -Compress)) {
            throw 'Benchmark inputs changed'
        }
        $offset = if (Test-Path $log) { (Get-Item $log).Length } else { 0 }
        $name = "$($i+1)-$key"
        Write-Host "Run $name SHA256 $expected"
        & $play -GameDir $GameDir -Benchmark -BenchLight -BenchmarkDll $dll
        if ((Get-WtoSha $installed) -ne $expected) { throw 'Installed DLL changed' }
        Save-WtoSessionLog $offset (Join-Path $OutputDir "$name.log")
    }
} finally {
    if ((Get-WtoSha $installed) -ne $normalHash) {
        if ((Get-WtoSha $normal) -ne $normalHash -or
            (Get-WtoSha $installed) -notin @($manifest.variants.C.sha256,$manifest.variants.CPP.sha256)) {
            throw 'Independent native changes detected. Check deployment.'
        }
        & $play -GameDir $GameDir -NoLaunch
        if ((Get-WtoSha $installed) -ne $normalHash) { throw 'Normal DLL restore failed' }
    }
}
& $python -B (Join-Path $PSScriptRoot '..\compare_builds.py') $OutputDir
if ($LASTEXITCODE) { throw 'Invalid comparison' }
