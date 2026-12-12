#requires -Version 5.1
# Apply only to the exact three maps reviewed for this iteration, never an editor save.
param([string]$GameDir='D:\Games\Warfare',[switch]$Apply)
$ErrorActionPreference='Stop'
if (Get-Process warfare,warfare_editor -ErrorAction SilentlyContinue) { throw 'Close Warfare and the editor.' }
$perl = (Get-Command perl.exe -ErrorAction SilentlyContinue).Source
if (!$perl) { $perl = Join-Path $env:ProgramFiles 'Git\usr\bin\perl.exe' }
$editor = Join-Path $PSScriptRoot 'spawn_squad_proto.pl'
$pre = @{
    mission11a='705D63E221901DFFD98F6244306D59B0C4A57167ECA6E7855F4F69D49C10C70F'
    missionN2='B3983229662D4D39C236ECB48BE44FE3CC706FB575529B6BD3623CD88F738030'
    mission3c='DE46C9712CD33C373951ACCB70A765DFC356357D354DEF9181273833C8C879D3'
}
$post = @{
    mission11a='DF619D9C20B6A1111A1C7654AC2C7219142D0FAB47A22824E39B8C3A95631410'
    missionN2='8746865E06300F6CBFC98EC95D55C454BA5BE7B45B8E658D943576B1A837A36E'
    mission3c='37EB228689860707F0CA69BBBDD5F01A024CBE65333300DE49CCA9D1A4B98307'
}
$targets = @{ mission11a=@('delta11','delta12'); missionN2=@('groups=scouts'); mission3c=@('deltacrew') }
$dir = Join-Path $GameDir 'basis\spawns'
$stage = Join-Path ([IO.Path]::GetTempPath()) ('wto-maps-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $stage | Out-Null
try {
    foreach ($table in 'squads','humans') {
        $rel = "basis\scripts\species\$table.xml"
        if ((Get-FileHash (Join-Path $GameDir $rel)).Hash -ne (Get-FileHash (Join-Path $PSScriptRoot "..\..\$rel")).Hash) {
            throw "Deploy the matching $table.xml first."
        }
    }
    foreach ($id in $pre.Keys) {
        $file = Join-Path $dir "$id.spawn"
        $hash = (Get-FileHash -LiteralPath $file).Hash
        if ($hash -eq $post[$id]) { Write-Host "$id already updated"; continue }
        if ($hash -ne $pre[$id]) { throw "Local changes in $file" }
        $tmp = Join-Path $stage "$id.spawn"
        Copy-Item -LiteralPath $file -Destination $tmp
        $prototype = if ($id -eq 'mission11a') {
            'us_delta_sniper_01__c140__m1__tus_delta_sniper_m24__m2__tus_delta_sniper_m99'
        } else { 'us_delta_sniper_01__c80__m1__tus_delta_sniper_m24__m2__tus_delta_sniper_m24' }
        foreach ($target in $targets[$id]) {
            & $perl $editor $tmp $target $prototype
            if ($LASTEXITCODE) { throw "Conversion failed for $id" }
        }
        if ((Get-FileHash $tmp).Hash -ne $post[$id]) { throw "Unexpected result for $id" }
    }
    if (!$Apply) { Write-Host 'Preview only. Game unchanged.'; return }
    foreach ($candidate in Get-ChildItem -LiteralPath $stage -Filter '*.spawn' -File) {
        $target = Join-Path $dir $candidate.Name
        if ((Get-Process warfare,warfare_editor -ErrorAction SilentlyContinue) -or
            (Get-FileHash -LiteralPath $target).Hash -ne $pre[$candidate.BaseName]) { throw "Conflict: $target" }
        Copy-Item -LiteralPath $candidate.FullName -Destination $target
        if ((Get-FileHash $target).Hash -ne $post[$candidate.BaseName]) { throw "Verification failed: $target" }
        Write-Host "Verified $target"
    }
} finally {
    if ((Resolve-Path -LiteralPath $stage).Path -eq $stage -and (Split-Path $stage -Leaf) -match '^wto-maps-[a-f0-9]{32}$') {
        Remove-Item -LiteralPath $stage -Recurse -Force
    }
}
