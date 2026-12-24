#requires -Version 5.1
# Test profile switching without touching the actual game or launching it.
$ErrorActionPreference = 'Stop'
$root = (Get-Item (Join-Path $PSScriptRoot '..\..')).FullName
$temp = Join-Path ([IO.Path]::GetTempPath()) ('wto-test-' + [guid]::NewGuid().ToString('N'))
$game = Join-Path $temp 'game'
$paths = 'basis\scripts\difficulty_modes.xml','basis\locale\strres.xml'
try {
    $zig = 'D:\Games\_wto_tools\zig14\ziglang\zig.exe'
    $tcc = 'D:\Games\_wto_tools\tcc\tcc.exe'
    if ((Test-Path $zig) -and (Test-Path $tcc)) {
        [void][IO.Directory]::CreateDirectory($temp)
        $obj = Join-Path $temp 'options.o'
        & $zig c++ -target x86-freestanding-none -mcpu=i686 -std=c++17 -O2 -ffreestanding -fno-exceptions -fno-rtti -fno-stack-protector -mstackrealign -c "$PSScriptRoot\difficulty_options.cpp" -o $obj
        if ($LASTEXITCODE) { throw 'Difficulty options build failed' }
        & $tcc -m32 -Wall -DWTO_CPP -I "$root\tools\native\src" $obj -run "$PSScriptRoot\difficulty.c"
        if ($LASTEXITCODE) { throw 'Difficulty options test failed' }
    }
    $ui = Get-Content -Raw -LiteralPath (Join-Path $root 'basis\scripts\ui\DifficultySelect.txt')
    foreach ($pair in @('WtoLight wto_difficulty_light','EasyButton wto_difficulty_standard','NormalButton options_difficulty_normal')) {
        $button,$label = $pair.Split(' ')
        if ($ui -notmatch "(?m)^$button\ttext_button[^\n]*(?:\r?\n\t[^\n]*)*\r?\n\t+text\t$label\r?$") {
            throw "Incorrect menu entry $button"
        }
    }
    foreach ($rel in ($paths + 'tools\deploy.ps1')) {
        $dst = Join-Path $temp $rel
        New-Item -Path (Split-Path -Parent $dst) -ItemType Directory -Force | Out-Null
        Copy-Item -LiteralPath (Join-Path $root $rel) -Destination $dst
    }
    New-Item -ItemType Directory -Path (Join-Path $game 'basis') -Force | Out-Null
    $scriptFile = Join-Path $temp 'tools\deploy.ps1'
    foreach ($light in $false,$true,$true,$false) {
        & $scriptFile -GameDir $game -Easy:$light
        foreach ($rel in $paths) {
            $dst = Join-Path $game $rel
            $doc = [xml]::new()
            $doc.Load($dst)
            if ($rel -like '*difficulty_modes.xml') {
                $rows = $doc.GetElementsByTagName('Row')
                if ($rows.Count -ne 5 -or ($rows[3].Cell.Data.InnerText -join '/') -ne 'wto_light/1/1/0.25/0.25' -or
                    ($rows[4].Cell.Data.InnerText -join '/') -ne 'wto_standard/1/1/0.5/0.5') { throw 'Incorrect menu factors' }
            } else {
                foreach ($id in 'wto_difficulty_light','wto_difficulty_standard') {
                    if (!$doc.DocumentElement.InnerText.Contains($id)) { throw "Missing $id" }
                }
            }
            if (!$light) {
                if ((Get-FileHash $dst).Hash -ne (Get-FileHash (Join-Path $root $rel)).Hash) { throw $rel }
            } elseif ($rel -like '*difficulty_modes.xml') {
                $rows = $doc.GetElementsByTagName('Row')
                if (($rows[1].Cell.Data.InnerText -join '/') -ne 'easy/1/1/0.25/0.25' -or
                    ($rows[2].Cell.Data.InnerText -join '/') -ne 'normal/1/1/1/1') { throw 'Incorrect difficulty values' }
            } elseif (!$doc.DocumentElement.InnerText.Contains((-join [char[]](0x41b,0x451,0x433,0x43a,0x430,0x44f)))) {
                throw 'Missing easy label'
            }
        }
    }
    Write-Host 'Difficulty profiles OK'
} finally {
    if ((Test-Path -LiteralPath $temp) -and (Resolve-Path -LiteralPath $temp).Path -eq $temp -and
        (Split-Path $temp -Leaf) -match '^wto-test-[a-f0-9]{32}$') {
        Remove-Item -LiteralPath $temp -Recurse -Force
    }
}
