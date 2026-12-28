#requires -Version 5.1
# Local acceptance suite. No game process is started.
param(
    [string]$LuaHost = 'D:\Games\_wto_tools\luahost\host.exe',
    [string]$GameDir = 'D:\Games\Warfare',
    [switch]$SkipLua
)
$ErrorActionPreference = 'Stop'
$oldPath = $env:PATH
Push-Location (Join-Path $PSScriptRoot '..')
try {
    foreach ($test in 'validate','tests\assets','tests\appearance','tests\vehicle_assets','tests\validation','tests\difficulty','tests\balance','tests\frame_times','tests\graphics','tests\hardware','tests\benchmark','tests\dialogs','tests\finale','tests\mission_loops') {
        & powershell.exe -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot "$test.ps1")
        if ($LASTEXITCODE) { throw "Failed: $test" }
    }
    $zig = 'D:\Games\_wto_tools\zig14\ziglang\zig.exe'
    $audit = Join-Path $env:TEMP ('wto-source-'+[guid]::NewGuid().ToString('N')+'.exe')
    try {
        & $zig c++ -std=c++17 -O1 tools/tests/source_audit.cpp -o $audit
        if ($LASTEXITCODE) { throw 'Source audit build failed' }
        & $audit
        if ($LASTEXITCODE) { throw 'Source audit failed' }
    } finally {
        if (Test-Path -LiteralPath $audit) { Remove-Item -LiteralPath $audit }
    }
    & (Join-Path $PSScriptRoot 'native\test-engine.ps1')
    & (Join-Path $PSScriptRoot 'editor\models.ps1') -Mode all -GameDir $GameDir
    foreach ($test in 'intro','pmc_loadout','trophy') {
        $exe = Join-Path $env:TEMP ("wto-$test-"+[guid]::NewGuid().ToString('N')+'.exe')
        try {
            if ($test -eq 'trophy') {
                & $zig c++ -std=c++17 -target x86-windows-gnu -O1 -fno-exceptions -fno-rtti tools/tests/trophy.cpp -o $exe
            } else {
                & $zig c++ -std=c++17 -O1 -Wno-unqualified-std-cast-call "tools/tests/$test.cpp" -lxmllite -lshlwapi -o $exe
            }
            if ($LASTEXITCODE) { throw "$test build failed" }
            & $exe
            if ($LASTEXITCODE) { throw "$test failed" }
        } finally {
            if (Test-Path -LiteralPath $exe) { Remove-Item -LiteralPath $exe }
        }
    }
    & (Join-Path $PSScriptRoot 'editor\beng12.ps1') -Base (Join-Path $GameDir 'basis')
    & (Join-Path $PSScriptRoot 'tests\beng12.ps1')
    & (Join-Path $PSScriptRoot 'editor\mog93.ps1') -Mode Test
    & (Join-Path $PSScriptRoot 'editor\mog93.ps1') -Mode Build -Base (Join-Path $GameDir 'basis')
    & (Join-Path $PSScriptRoot 'editor\map-art.ps1') -Mode All
    if (Test-Path -LiteralPath (Join-Path $GameDir 'basis\sounds') -PathType Container) {
        & (Join-Path $PSScriptRoot 'tests\voices.ps1') -GameDir $GameDir
    } else { Write-Warning 'Audio files skipped: the game sound directory is unavailable' }
    if (Test-Path -LiteralPath (Join-Path $GameDir 'basis\animations\new\skin\us_delta_01.mld')) {
        & (Join-Path $PSScriptRoot 'tests\delta_uv.ps1') -GameDir $GameDir
    } else { Write-Warning 'Delta UV checks skipped: original models unavailable' }
    if ((Test-Path -LiteralPath 'D:\Games\_wto_tools\tcc\tcc.exe') -and
        (Test-Path -LiteralPath (Join-Path $GameDir 'basis\textures\ui\pictures\tech_pic\UnitTypeIcon'))) {
        & (Join-Path $PSScriptRoot 'tests\badges.ps1') -GameDir $GameDir
    } else { Write-Warning 'Native badge checks skipped: TinyCC or game textures unavailable' }
    $tcc = 'D:\Games\_wto_tools\tcc\tcc.exe'
    if (Test-Path -LiteralPath $tcc -PathType Leaf) {
        $bin = Join-Path $GameDir 'bin\outrelease'
        if ((Test-Path -LiteralPath 'D:\Games\_wto_tools\zig14\ziglang\zig.exe') -and
            (Test-Path -LiteralPath (Join-Path $bin 'lua.dll'))) {
            & (Join-Path $PSScriptRoot 'tests\build_pair.ps1') -GameDir $GameDir
        } else { Write-Warning 'Build pair skipped: Zig or game lua.dll unavailable' }
        & $tcc -m32 -Wall -I tools/native/src -run tools/tests/path_blocker.c (Join-Path $bin 'logic.dll')
        if ($LASTEXITCODE) { throw 'Native test failed: path_blocker' }
        $rendererArgs = @()
        if ((Test-Path -LiteralPath (Join-Path $bin 'world2.dll')) -and
            (Test-Path -LiteralPath (Join-Path $bin 'render.dll'))) { $rendererArgs = @($bin) }
        & $tcc -m32 -Wall -I tools/native/src -run tools/tests/battle_perf.c @rendererArgs
        if ($LASTEXITCODE) { throw 'Native test failed: battle_perf' }
        & $tcc -m32 -Wall -I tools/native/src -run tools/tests/renderer_lifetime.c @rendererArgs
        if ($LASTEXITCODE) { throw 'Native test failed: renderer_lifetime' }
        & $tcc -m32 -Wall -I tools/native/src -run tools/tests/heal.c (Join-Path $bin 'logic.dll')
        if ($LASTEXITCODE) { throw 'Native test failed: heal' }
        foreach ($test in 'brem','brem_ui','crew','difficulty','pickup','release_trace','resources','affinity','frame_gaps') {
            & $tcc -m32 -Wall -I tools/native/src -run "tools/tests/$test.c"
            if ($LASTEXITCODE) { throw "Native test failed: $test" }
        }
    } else { Write-Warning 'Native mechanics tests skipped: TinyCC unavailable' }
    if ($SkipLua) { Write-Warning 'Lua tests skipped'; return }
    if (!(Test-Path -LiteralPath $LuaHost -PathType Leaf)) { throw "Need a Lua 5.0 host: $LuaHost" }
    $env:PATH = (Join-Path $GameDir 'bin\outrelease') + ';' + $oldPath
    if (Test-Path -LiteralPath $tcc -PathType Leaf) {
        # Use the same Lua exports as the selected game, even before a native build.
        $def = Join-Path ([IO.Path]::GetTempPath()) ('wto-lua-' + [guid]::NewGuid().ToString('N') + '.def')
        try {
            & $tcc -impdef (Join-Path $GameDir 'bin\outrelease\lua.dll') -o $def
            if ($LASTEXITCODE) { throw 'Could not read game Lua exports' }
            & $tcc -m32 -Wall -I tools/native/src $def -run tools/tests/active_units.c
            if ($LASTEXITCODE) { throw 'Native test failed: active_units' }
        } finally {
            if (Test-Path -LiteralPath $def -PathType Leaf) { Remove-Item -LiteralPath $def -Force }
        }
    }
    foreach ($test in 'optics','panel','tradeoffs','shop_price','replay','benchmark') {
        $result = & $LuaHost "tools/tests/$test.lua"
        $result
        if ($LASTEXITCODE -or !($result -match "\b$test OK$")) { throw "Lua test failed: $test" }
    }
    Write-Host 'Offline checks passed'
} finally {
    $env:PATH = $oldPath
    Pop-Location
}
