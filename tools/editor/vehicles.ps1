param(
    [string]$Zig='D:\Games\_wto_tools\zig14\ziglang\zig.exe',
    [switch]$Write,
    [switch]$Preview
)
$ErrorActionPreference='Stop'
$action=if($Write){'write'}else{'verify'}
$dir=Join-Path $env:TEMP ('wto-vehicles-'+[guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $dir | Out-Null
Push-Location -LiteralPath (Join-Path $PSScriptRoot '..\..')
try {
    $ground=@{Zig=$Zig;Write=$Write}
    if($Preview){$ground.Preview='docs/framework/research/vehicles'}
    & "$PSScriptRoot\ground.ps1" @ground
    foreach($src in 'editor/scud','editor/aviation','editor/vehicle_cards','tests/vehicle_tables'){
        $exe=Join-Path $dir ((Split-Path $src -Leaf)+'.exe')
        & $Zig c++ -std=c++17 -O1 -ffp-contract=off "tools/$src.cpp" -lgdiplus -lgdi32 -lshlwapi -lbcrypt -o $exe
        if($LASTEXITCODE){throw "Build failed $src"}
        if($src -eq 'tests/vehicle_tables'){ & $exe }else{ & $exe $action }
        if($LASTEXITCODE){throw "$action failed $src"}
        if($Preview -and $src -in 'editor/aviation','editor/vehicle_cards'){
            & $exe preview
            if($LASTEXITCODE){throw "Preview failed $src"}
        }
    }
    & "$PSScriptRoot\..\tests\vehicle_assets.ps1"
} finally {
    Pop-Location
    foreach($file in Get-ChildItem -LiteralPath $dir -File){
        if($file.Extension -notin '.exe','.pdb'){continue}
        for($i=0;$i -lt 10;$i++){
            try { Remove-Item -LiteralPath $file.FullName; break }
            catch { if($i -eq 9){throw}; Start-Sleep -Milliseconds 250 }
        }
    }
    if(!(Get-ChildItem -LiteralPath $dir)){Remove-Item -LiteralPath $dir}
}
