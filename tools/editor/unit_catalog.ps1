param(
    [string]$GameDir='D:\Games\Warfare',
    [string]$Zig='D:\Games\_wto_tools\zig14\ziglang\zig.exe',
    [switch]$Write
)
$ErrorActionPreference='Stop'
$exe=Join-Path $env:TEMP ('wto-unit-catalog-'+[guid]::NewGuid().ToString('N')+'.exe')
Push-Location -LiteralPath (Join-Path $PSScriptRoot '..\..')
try {
    & $Zig c++ -std=c++17 -O1 -Wall tools/editor/unit_catalog.cpp -municode -lshlwapi -lbcrypt -o $exe
    if($LASTEXITCODE){throw 'Catalog build failed'}
    $action=if($Write){'write'}else{'verify'}
    & $exe $GameDir $action
    if($LASTEXITCODE){throw "Catalog $action failed"}
} finally {
    Pop-Location
    foreach($path in $exe,([IO.Path]::ChangeExtension($exe,'pdb'))){
        if(Test-Path -LiteralPath $path){Remove-Item -LiteralPath $path}
    }
}
