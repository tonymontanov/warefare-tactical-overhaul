param(
    [string]$GameDir='D:\Games\Warfare',
    [string]$Zig='D:\Games\_wto_tools\zig14\ziglang\zig.exe',
    [switch]$Write,
    [string]$Preview
)
$ErrorActionPreference='Stop'
$exe=Join-Path $env:TEMP ('wto-ground-'+[guid]::NewGuid().ToString('N')+'.exe')
Push-Location -LiteralPath (Join-Path $PSScriptRoot '..\..')
try {
    & $Zig c++ -std=c++17 -O1 -ffp-contract=off -Wall tools/editor/ground.cpp -municode -lgdiplus -lshlwapi -lbcrypt -o $exe
    if($LASTEXITCODE){throw 'Ground build failed'}
    $action=if($Write){'write'}else{'verify'}
    $params=@('basis',$GameDir,$action)
    if($Preview){$params+=$Preview}
    & $exe @params
    if($LASTEXITCODE){throw "Ground $action failed"}
} finally {
    Pop-Location
    foreach($path in $exe,([IO.Path]::ChangeExtension($exe,'pdb'))){
        for($i=0;(Test-Path -LiteralPath $path) -and $i -lt 10;$i++){
            try { Remove-Item -LiteralPath $path; break }
            catch { if($i -eq 9){throw}; Start-Sleep -Milliseconds 250 }
        }
    }
}
