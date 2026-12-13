# No game process or player files.
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot '..\native\graphics.ps1')
$root = Join-Path $env:TEMP ([guid]::NewGuid().ToString('N'))
$profile = '0123456789abcdef0123456789abcdef'
$dir = Join-Path $root $profile
$file = Join-Path $dir 'gameoptions.xml'
$data = "<GameOptions>`r`n<render.shadows>1</render.shadows><render.forcedLowLOD>0</render.forcedLowLOD><other>7</other></GameOptions>"
[void][IO.Directory]::CreateDirectory($dir)
try {
    [IO.File]::WriteAllText((Join-Path $root current),$profile)
    [IO.File]::WriteAllText($file,$data)
    $initial = (Get-FileHash $file).Hash
    foreach ($mode in 'Battle','Models','Shadows','Default') {
        Invoke-WtoGraphics $root $mode {
            $doc = [xml][IO.File]::ReadAllText($file)
            if ($doc.GameOptions.'render.shadows' -ne [int]($mode -in 'Default','Models') -or
                $doc.GameOptions.'render.forcedLowLOD' -ne [int]($mode -in 'Battle','Models')) { throw "Bad mode $mode" }
        }
        if ((Get-FileHash $file).Hash -ne $initial -or (Test-Path "$file.wto-session")) { throw 'Restore failed' }
    }
    try {
        Invoke-WtoGraphics $root Battle {
            [IO.File]::WriteAllText($file,[IO.File]::ReadAllText($file).Replace('>7<','>9<'))
            throw 'Test failure'
        }
    } catch { if ($_.Exception.Message -ne 'Test failure') { throw } }
    if ([IO.File]::ReadAllText($file) -cne $data.Replace('>7<','>9<')) { throw 'Lost unrelated settings' }
    [IO.File]::WriteAllText("$file.wto-session","Shadows`n$data")
    [IO.File]::WriteAllText($file,$data.Replace('>1<','>0<'))
    Invoke-WtoGraphics $root Default { if ([IO.File]::ReadAllText($file) -cne $data) { throw 'Recovery failed' } }
    [IO.File]::WriteAllText($file,'<GameOptions/>')
    try { Invoke-WtoGraphics $root Models { throw 'Unexpected execution' } }
    catch { if ($_.Exception.Message -notlike 'Unsupported render.*') { throw } }
    Write-Output 'Graphics presets and recovery OK'
} finally {
    foreach ($f in $file,"$file.wto-session",(Join-Path $root current)) { [IO.File]::Delete($f) }
    [IO.Directory]::Delete($dir)
    [IO.Directory]::Delete($root)
}
