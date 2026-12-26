param(
    [string]$Zig='D:\Games\_wto_tools\zig14\ziglang\zig.exe',
    [switch]$Write
)
$ErrorActionPreference='Stop'
$temp=Join-Path $env:TEMP ('wto-beng12-test-'+[guid]::NewGuid().ToString('N'))
[void][IO.Directory]::CreateDirectory($temp)
$exe=Join-Path $temp 'beng12-test.exe'
Push-Location (Join-Path $PSScriptRoot '..\..')
try {
    & $Zig c++ -std=c++17 -O1 -Wall -Wextra tools/tests/beng12.cpp -o $exe
    if($LASTEXITCODE){throw 'Beng12 build failed'}
    if ($Write) { & $exe --write } else { & $exe }
    if($LASTEXITCODE){throw 'Beng12 checks failed'}
} finally {
    Pop-Location
    Get-ChildItem -LiteralPath $temp -File | Remove-Item
    [IO.Directory]::Delete($temp)
}
