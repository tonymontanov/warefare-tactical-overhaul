#requires -Version 5.1
# Test profile switching without touching the actual game or launching it.
$ErrorActionPreference = 'Stop'
$root = (Get-Item (Join-Path $PSScriptRoot '..\..')).FullName
$temp = Join-Path ([IO.Path]::GetTempPath()) ('wto-test-' + [guid]::NewGuid().ToString('N'))
$game = Join-Path $temp 'game'
$paths = 'basis\scripts\difficulty_modes.xml','basis\locale\strres.xml'
try {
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
