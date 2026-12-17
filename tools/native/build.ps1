# Builds wto.dll (32-bit) with TinyCC and puts it into the mod's bin\outrelease\.
#
#   build.ps1                     build
#   build.ps1 -Tcc <path>         use another tcc.exe
#
# Needs TinyCC 0.9.27 win32 (tcc-0.9.27-win32-bin.zip), by default in D:\Games\_wto_tools\tcc.
# The import definition for lua.dll is generated from the game's own lua.dll, nothing is copied from it.
param(
    [string]$Tcc     = 'D:\Games\_wto_tools\tcc\tcc.exe',
    [string]$GameDir = 'D:\Games\Warfare',
    [string]$Zig = 'D:\Games\_wto_tools\zig14\ziglang\zig.exe',
    [switch]$COnly
)

$ErrorActionPreference = 'Stop'
$Src   = Join-Path $PSScriptRoot 'src'
$Build = Join-Path $PSScriptRoot 'build'
$Out   = Join-Path $PSScriptRoot '..\..\bin\outrelease\wto.dll'

if (-not (Test-Path -LiteralPath $Tcc)) { throw "tcc.exe not found: $Tcc" }
New-Item -ItemType Directory -Force -Path $Build | Out-Null

# lua.def: export list of the game's lua.dll, so that wto.dll imports the Lua API from it
& $Tcc -impdef (Join-Path $GameDir 'bin\outrelease\lua.dll') -o (Join-Path $Build 'lua.def')
if ($LASTEXITCODE -ne 0) { throw 'tcc -impdef failed' }

# Link freestanding i386 object code directly into the x86 DLL.
# -COnly keeps a reference build for machines without Zig.
$temp = Join-Path ([IO.Path]::GetTempPath()) ('wto-build-' + [guid]::NewGuid().ToString('N'))
[void][IO.Directory]::CreateDirectory($temp)
$obj = Join-Path $temp 'geometry.o'
$test = Join-Path $temp 'battle.exe'
try {
    $extraArgs = @()
    if (!$COnly -and (Test-Path -LiteralPath $Zig -PathType Leaf)) {
        & $Zig c++ -target x86-freestanding-none -mcpu=i686 -std=c++17 -DWTO_CPP -O3 -ffreestanding -fno-exceptions -fno-rtti -fno-stack-protector -mstackrealign -c (Join-Path $Src 'geometry.cpp') -o $obj
        if ($LASTEXITCODE) { throw 'C++ geometry build failed' }
        $extraArgs = @('-DWTO_CPP', $obj)
        & $Tcc -m32 -Wall -I $Src (Join-Path $PSScriptRoot '..\tests\battle_perf.c') @extraArgs -o $test
        if ($LASTEXITCODE) { throw 'C++ integration build failed' }
        & $test (Join-Path $GameDir 'bin\outrelease')
        if ($LASTEXITCODE) { throw 'C++ integration checks failed' }
        Write-Host 'Geometry: C++17'
    } else {
        if (!$COnly) { Write-Warning 'Zig not found, using C geometry' }
        Write-Host 'Geometry: C'
    }
    & $Tcc -shared -m32 -O2 -Wall -I $Src -o $Out (Join-Path $Src 'wto.c') (Join-Path $Src 'md5.c') (Join-Path $Build 'lua.def') @extraArgs
    if ($LASTEXITCODE -ne 0) { throw 'tcc build failed' }
} finally {
    foreach ($path in @($obj,$test,$temp)) {
        if (Test-Path -LiteralPath $path) { Remove-Item -LiteralPath $path -Force }
    }
}

# tcc also writes an import definition for the new DLL next to it; the mod does not need it
$extra = [System.IO.Path]::ChangeExtension((Resolve-Path $Out).Path, '.def')
if (Test-Path -LiteralPath $extra) { Remove-Item -LiteralPath $extra -Force -Confirm:$false }

$item = Get-Item -LiteralPath $Out
Write-Host "Built $($item.FullName), $($item.Length) bytes"
