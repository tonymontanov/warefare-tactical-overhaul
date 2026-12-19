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
    [switch]$COnly,
    [switch]$MeasureKernels,
    [string]$OutputFile,
    [hashtable]$BuildInfo
)

$ErrorActionPreference = 'Stop'
$Src = Join-Path $PSScriptRoot 'src'
if (-not (Test-Path -LiteralPath $Tcc -PathType Leaf)) { throw "tcc.exe not found: $Tcc" }
$cpp = !$COnly -and (Test-Path -LiteralPath $Zig -PathType Leaf)
if ($MeasureKernels -and (!$cpp -or $OutputFile)) { throw "MeasureKernels requires C++ and does not publish a DLL" }
if (!$cpp -and !$COnly) {
    if ($OutputFile) { throw "Zig required for C++ build: $Zig" }
    Write-Warning 'Zig not found, using C geometry'
}
$out = if ($OutputFile) { $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($OutputFile) }
       else { Join-Path $PSScriptRoot '..\..\bin\outrelease\wto.dll' }

# Build with a stable PE export name, even when comparing different variants.
$temp = Join-Path ([IO.Path]::GetTempPath()) ('wto-build-' + [guid]::NewGuid().ToString('N'))
[void][IO.Directory]::CreateDirectory($temp)
$obj = Join-Path $temp 'geometry.o'
$test = Join-Path $temp 'battle.exe'
$dll = Join-Path $temp 'wto.dll'
$def = Join-Path $temp 'lua.def'
$flags = @('-shared','-m32','-O2','-Wall')
$zigFlags = @()
try {
    & $Tcc -impdef (Join-Path $GameDir 'bin\outrelease\lua.dll') -o $def
    if ($LASTEXITCODE) { throw 'tcc -impdef failed' }
    $extraArgs = @()
    $testArgs = @()
    $testObj = Join-Path $temp "gap68.o"
    if ($cpp) {
        $zigFlags = '-target x86-freestanding-none -mcpu=i686 -std=c++17 -DWTO_CPP -O3 -ffreestanding -fno-exceptions -fno-rtti -fno-stack-protector -mstackrealign -c' -split ' '
        & $Zig c++ @zigFlags (Join-Path $Src 'runtime.cpp') -o $obj
        if ($LASTEXITCODE) { throw 'C++ geometry build failed' }
        $extraArgs = @('-DWTO_CPP', $obj)
        & $Zig c++ @zigFlags (Join-Path $PSScriptRoot "..\tests\gap68.cpp") -o $testObj
        if ($LASTEXITCODE) { throw "C++ gap68 test build failed" }
        $testArgs = @($testObj)
        Write-Host 'Geometry: C++17'
    } else { Write-Host 'Geometry: C' }
    if ($cpp -or $OutputFile) {
        & $Tcc -m32 -Wall -I $Src (Join-Path $PSScriptRoot '..\tests\battle_perf.c') @extraArgs @testArgs -o $test
        if ($LASTEXITCODE) { throw 'Geometry integration build failed' }
        & $test (Join-Path $GameDir 'bin\outrelease')
        if ($LASTEXITCODE) { throw 'Geometry integration checks failed' }
        if ($MeasureKernels) {
            foreach ($name in 'inverse_dispatch','dyn_names','heal_percent','parallel_geometry') {
                $link = @()
                if ($name -ne 'heal_percent') { $link = @($obj) }
                & $Zig c++ @zigFlags (Join-Path $PSScriptRoot "..\tests\$name.cpp") -o $testObj
                if ($LASTEXITCODE) { throw "Failed to compile $name" }
                & $Tcc -m32 $testObj @link -o $test
                if ($LASTEXITCODE) { throw "Failed to link $name" }
                & $test
                if ($LASTEXITCODE) { throw "Failed to run $name" }
            }
            return
        }
    }
    & $Tcc @flags -I $Src -o $dll (Join-Path $Src 'wto.c') (Join-Path $Src 'md5.c') $def @extraArgs
    if ($LASTEXITCODE) { throw 'tcc build failed' }
    if ($cpp) { $flags += '-DWTO_CPP' }
    if ($null -ne $BuildInfo) { $BuildInfo.flags = @{tcc=$flags; zig=$zigFlags} }
    [IO.File]::Copy($dll,$out,(!$OutputFile))
} finally {
    foreach ($path in @($obj,$testObj,$test,$dll,$def,(Join-Path $temp 'wto.def'))) {
        if (Test-Path -LiteralPath $path) { Remove-Item -LiteralPath $path -Force }
    }
    [IO.Directory]::Delete($temp)
}

$item = Get-Item -LiteralPath $out
Write-Host "Built $($item.FullName), $($item.Length) bytes"
