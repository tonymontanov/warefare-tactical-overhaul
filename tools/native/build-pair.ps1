# Generate both x86 variants and publish manifest.json only after all checks pass.
param(
    [Parameter(Mandatory)][string]$OutputDir,
    [string]$Tcc = 'D:\Games\_wto_tools\tcc\tcc.exe',
    [string]$GameDir = 'D:\Games\Warfare',
    [string]$Zig = 'D:\Games\_wto_tools\zig14\ziglang\zig.exe'
)
$ErrorActionPreference = 'Stop'
$build = Join-Path $PSScriptRoot 'build.ps1'
$lua = Join-Path $GameDir 'bin\outrelease\lua.dll'
function Get-WtoSourceHash {
    $items = @(Get-ChildItem -LiteralPath (Join-Path $PSScriptRoot 'src') -File | Sort-Object Name)
    $items += Get-Item -LiteralPath $build
    $keys = foreach ($item in $items) {
        $item.Name + ':' + (Get-FileHash -LiteralPath $item.FullName -Algorithm SHA256).Hash
    }
    $sha = [Security.Cryptography.SHA256]::Create()
    try { [BitConverter]::ToString($sha.ComputeHash([Text.Encoding]::UTF8.GetBytes(($keys -join '|')))).Replace('-','') }
    finally { $sha.Dispose() }
}

$tccVersion = & $Tcc -v
if ($LASTEXITCODE -or !$tccVersion) { throw 'Cannot identify TCC' }
$zigVersion = & $Zig version
if ($LASTEXITCODE -or !$zigVersion) { throw 'Cannot identify Zig' }
$manifest = [ordered]@{
    compilers = @{tcc="$tccVersion"; zig="$zigVersion"}
    sourceSha256 = Get-WtoSourceHash
    luaSha256 = (Get-FileHash -LiteralPath $lua).Hash
    variants = [ordered]@{}
}
$dir = (New-Item -ItemType Directory -Path $OutputDir).FullName
foreach ($key in 'C','CPP') {
    $info = @{file="$key.dll"}
    $path = Join-Path $dir $info.file
    & $build -Tcc $Tcc -Zig $Zig -GameDir $GameDir -COnly:($key -eq 'C') -OutputFile $path -BuildInfo $info
    $bytes = [IO.File]::ReadAllBytes($path)
    $pe = [BitConverter]::ToInt32($bytes,60)
    if ([BitConverter]::ToUInt16($bytes,0) -ne 0x5A4D -or
        [BitConverter]::ToUInt32($bytes,$pe) -ne 0x4550 -or
        [BitConverter]::ToUInt16($bytes,$pe+4) -ne 0x14C -or
        !([BitConverter]::ToUInt16($bytes,$pe+22) -band 0x2000) -or
        [BitConverter]::ToUInt16($bytes,$pe+24) -ne 0x10B) { throw "Expected x86 DLL: $path" }
    $info.sha256 = (Get-FileHash -LiteralPath $path).Hash
    $manifest.variants[$key] = $info
}
if ($manifest.variants.C.sha256 -eq $manifest.variants.CPP.sha256) { throw 'Identical variants' }
if ($manifest.sourceSha256 -ne (Get-WtoSourceHash) -or $manifest.luaSha256 -ne (Get-FileHash -LiteralPath $lua).Hash) {
    throw 'Build inputs changed'
}
$manifest | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $dir 'manifest.json') -Encoding UTF8
