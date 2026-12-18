# Offline integration test. Only the private temporary directory may change.
param(
    [string]$GameDir = 'D:\Games\Warfare',
    [string]$Tcc = 'D:\Games\_wto_tools\tcc\tcc.exe',
    [string]$Zig = 'D:\Games\_wto_tools\zig14\ziglang\zig.exe'
)
$ErrorActionPreference = 'Stop'
$buildPair = Join-Path $PSScriptRoot '..\native\build-pair.ps1'
$modDll = Join-Path $PSScriptRoot '..\..\bin\outrelease\wto.dll'
$before = (Get-FileHash -LiteralPath $modDll).Hash
$root = Join-Path ([IO.Path]::GetTempPath()) ('wto pair ' + [guid]::NewGuid().ToString('N'))
$options = @{ GameDir=$GameDir; Tcc=$Tcc; Zig=$Zig }

function Test-WtoBuildArtifact([string]$Path, [string]$Kind, [string]$Hash) {
    if ((Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash -ne $Hash) {
        throw "Wrong SHA256 for $Path"
    }
    $bytes = [IO.File]::ReadAllBytes($Path)
    $pe = [BitConverter]::ToInt32($bytes, 60)
    if ([BitConverter]::ToUInt16($bytes, 0) -ne 0x5a4d -or
        [BitConverter]::ToUInt32($bytes, $pe) -ne 0x4550 -or
        [BitConverter]::ToUInt16($bytes, $pe+4) -ne 0x14c -or
        [BitConverter]::ToUInt16($bytes, $pe+24) -ne 0x10b -or
        !([BitConverter]::ToUInt16($bytes, $pe+22) -band 0x2000)) {
        throw "Expected an x86 PE32 DLL in $Path"
    }
    $marker = if ($Kind -eq 'C') { 'geometry: C' } else { 'geometry: C++17' }
    if (![Text.Encoding]::ASCII.GetString($bytes).Contains($marker + [char]0)) {
        throw "Missing $marker in $Path"
    }
}

[void](New-Item -ItemType Directory -Path $root)
try {
    $missing = Join-Path $root 'missing'
    $failed = $false
    try { & $buildPair -OutputDir $missing -Zig "$root\missing.exe" -Tcc $Tcc -GameDir $GameDir }
    catch { $failed = $true }
    if (!$failed -or (Test-Path -LiteralPath "$missing\manifest.json")) {
        throw 'Missing Zig allowed an invalid comparison'
    }

    foreach ($run in 'first','second') {
        $out = Join-Path $root $run
        & $buildPair -OutputDir $out @options
        $manifest = Get-Content -LiteralPath "$out\manifest.json" -Raw -Encoding UTF8 | ConvertFrom-Json
        if (!$manifest.compilers.tcc -or !$manifest.compilers.zig -or
            $manifest.sourceSha256 -notmatch '^[0-9a-f]{64}$' -or
            $manifest.luaSha256 -ne (Get-FileHash -LiteralPath "$GameDir\bin\outrelease\lua.dll").Hash -or
            $manifest.variants.C.flags.tcc -contains '-DWTO_CPP' -or
            $manifest.variants.CPP.flags.tcc -notcontains '-DWTO_CPP' -or
            $manifest.variants.CPP.flags.zig -notcontains '-std=c++17') {
            throw 'Invalid build metadata'
        }
        foreach ($kind in 'C','CPP') {
            Test-WtoBuildArtifact "$out\$kind.dll" $kind $manifest.variants.$kind.sha256
        }
        if ($run -eq 'first') {
            $first = $manifest.variants
            Start-Sleep -Seconds 1
        } else {
            foreach ($kind in 'C','CPP') {
                if ($first.$kind.sha256 -ne $manifest.variants.$kind.sha256) {
                    throw "$kind build not reproducible"
                }
            }
        }
    }

    [IO.File]::WriteAllText("$out\C.dll", 'independent')
    $failed = $false
    try { & $buildPair -OutputDir $out @options }
    catch { $failed = $true }
    if (!$failed -or [IO.File]::ReadAllText("$out\C.dll") -ne 'independent') {
        throw 'Existing artifact was not protected'
    }
} finally {
    foreach ($run in 'first','second','missing') {
        $out = Join-Path $root $run
        if (!(Test-Path -LiteralPath $out)) { continue }
        foreach ($name in 'manifest.json','C.dll','CPP.dll') {
            $path = Join-Path $out $name
            if (Test-Path -LiteralPath $path) { Remove-Item -LiteralPath $path -Force }
        }
        [IO.Directory]::Delete($out)
    }
    [IO.Directory]::Delete($root)
    if ((Get-FileHash -LiteralPath $modDll).Hash -ne $before) { throw 'Mod DLL changed' }
}
Write-Host 'Build pair OK'
