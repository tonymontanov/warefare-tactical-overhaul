# WTO native installer (workstream W6, stage A).
#
# Patches lua.dll of the installed game so that luaopen_base also calls
# luaopen_io and luaopen_loadlib (both already exported by lua.dll, just never called).
# Details and byte-level rationale: docs\framework\research\R6_engine_notes.md, section 5.
#
#   install.ps1                 apply the patch (keeps the original in <game>\_wto_native\)
#   install.ps1 -Restore        put the original lua.dll back
#   install.ps1 -Status         report what is installed, change nothing
#   install.ps1 -DryRun         show what would be done, change nothing
#   install.ps1 -SelfTestOn     put a temporary basis\userexec.lua that writes wto_log.txt (only if none exists)
#   install.ps1 -SelfTestOff    remove that temporary file (only if it is ours)
#   install.ps1 -TestExeOn      copy the mod's warfare.exe next to the game DLLs as warfare_wto_test.exe (overwrites nothing)
#   install.ps1 -TestExeOff     remove that copy
#
# The script refuses to touch a lua.dll whose MD5 is neither the known original nor the known patched one.
param(
    [string]$GameDir = 'D:\Games\Warfare',
    [switch]$Restore,
    [switch]$Status,
    [switch]$DryRun,
    [switch]$SelfTestOn,
    [switch]$SelfTestOff,
    [switch]$TestExeOn,
    [switch]$TestExeOff,
    [string]$WtoSrc
)

$ErrorActionPreference = 'Stop'

$OrigMd5    = '09ef5dd3872e39bfbf74e103b6830645'
$PatchedMd5 = '91d015d88d5513f90cfe751efb055400'

$Target    = Join-Path $GameDir 'bin\outrelease\lua.dll'
$BackupDir = Join-Path $GameDir '_wto_native'
$Backup    = Join-Path $BackupDir 'lua.dll.orig'
$UserExec  = Join-Path $GameDir 'basis\userexec.lua'
$SelfTest  = Join-Path $PSScriptRoot 'selftest_userexec.lua'
$Marker    = 'WTO-SELFTEST'

# offset, expected original bytes, new bytes (hex)
$Patches = @(
    # .text VirtualSize 0x1586C -> 0x16000, so the stub below is inside the mapped section
    @{ Offset = 0x1E0;   Old = '6C580100';       New = '00600100' },
    # tail of luaopen_base (add esp,2Ch / xor eax,eax / pop esi / ret) -> jmp stub / nop / nop
    @{ Offset = 0x45E0;  Old = '83C42C33C05EC3'; New = 'E99B2201009090' },
    # stub in the zero padding after the last function of .text:
    #   add esp,2Ch
    #   push esi / call lua_gettop / add esp,4 / push eax
    #   push esi / call luaopen_io / add esp,4
    #   push esi / call luaopen_loadlib / add esp,4
    #   push esi / call lua_settop / add esp,8
    #   xor eax,eax / pop esi / ret
    @{ Offset = 0x16880
       Old = '00' * 44
       New = '83C42C56E817A9FEFF83C4045056E8DD40FFFF83C40456E88460FFFF83C40456E80BA9FEFF83C40833C05EC3' }
)

function Get-Md5([byte[]]$bytes) {
    $md5 = [System.Security.Cryptography.MD5]::Create()
    try { return ([System.BitConverter]::ToString($md5.ComputeHash($bytes)) -replace '-', '').ToLower() }
    finally { $md5.Dispose() }
}

function ConvertFrom-Hex([string]$hex) {
    $out = New-Object byte[] ($hex.Length / 2)
    for ($i = 0; $i -lt $out.Length; $i++) { $out[$i] = [Convert]::ToByte($hex.Substring(2 * $i, 2), 16) }
    return ,$out
}

function Get-State {
    if (-not (Test-Path -LiteralPath $Target)) { throw "lua.dll not found: $Target" }
    $md5 = Get-Md5 ([System.IO.File]::ReadAllBytes($Target))
    if ($md5 -eq $OrigMd5)    { return 'original' }
    if ($md5 -eq $PatchedMd5) { return 'patched' }
    return "unknown ($md5)"
}

# ---- self-test helper ---------------------------------------------------------------------------

if ($SelfTestOn) {
    if (Test-Path -LiteralPath $UserExec) {
        $text = [System.IO.File]::ReadAllText($UserExec)
        if ($text -notmatch $Marker) { throw "basis\userexec.lua already exists and is not ours; not touching it." }
    }
    if ($DryRun) { Write-Host "Would copy $SelfTest -> $UserExec"; return }
    Copy-Item -LiteralPath $SelfTest -Destination $UserExec -Force
    Write-Host "Self-test script placed: $UserExec"
    return
}

if ($SelfTestOff) {
    if (-not (Test-Path -LiteralPath $UserExec)) { Write-Host 'No basis\userexec.lua, nothing to remove.'; return }
    $text = [System.IO.File]::ReadAllText($UserExec)
    if ($text -notmatch $Marker) { throw "basis\userexec.lua is not the WTO self-test; not touching it." }
    if ($DryRun) { Write-Host "Would remove $UserExec"; return }
    Remove-Item -LiteralPath $UserExec -Force -Confirm:$false
    Write-Host "Self-test script removed: $UserExec"
    return
}

# ---- test launcher ------------------------------------------------------------------------------
# The mod's unprotected warfare.exe only works from the game's own bin\outrelease folder.

$ModExe  = Join-Path $PSScriptRoot '..\..\bin\outrelease\warfare.exe'
$TestExe = Join-Path $GameDir 'bin\outrelease\warfare_wto_test.exe'

if ($TestExeOn) {
    if ($DryRun) { Write-Host "Would copy $ModExe -> $TestExe"; return }
    Copy-Item -LiteralPath $ModExe -Destination $TestExe -Force
    Write-Host "Test launcher placed: $TestExe"
    return
}

if ($TestExeOff) {
    if (-not (Test-Path -LiteralPath $TestExe)) { Write-Host 'No test launcher, nothing to remove.'; return }
    if ($DryRun) { Write-Host "Would remove $TestExe"; return }
    Remove-Item -LiteralPath $TestExe -Force -Confirm:$false
    Write-Host "Test launcher removed: $TestExe"
    return
}

# ---- lua.dll --------------------------------------------------------------------------------------

# ---- wto.dll --------------------------------------------------------------------------------------
# Our own DLL (built by build.ps1). Installed together with the patch, removed by -Restore.

if (!$WtoSrc) { $WtoSrc = Join-Path $PSScriptRoot '..\..\bin\outrelease\wto.dll' }
$WtoDst = Join-Path $GameDir 'bin\outrelease\wto.dll'

$state = Get-State
Write-Host "lua.dll state: $state"
if (Test-Path -LiteralPath $Backup) { Write-Host "backup present: $Backup" } else { Write-Host 'backup present: no' }

if ($Status) {
    if (Test-Path -LiteralPath $WtoDst) { Write-Host 'wto.dll: installed' } else { Write-Host 'wto.dll: not installed' }
    return
}

if ($state -notin 'original','patched') { throw 'lua.dll is neither the known original nor the known patched file. Nothing changed.' }

if ($Restore) {
    if ((Test-Path -LiteralPath $WtoDst) -and !(Test-Path -LiteralPath $WtoDst -PathType Leaf)) {
        throw "Expected a file at $WtoDst"
    }
    if ($state -eq 'patched') {
        if (!(Test-Path -LiteralPath $Backup -PathType Leaf)) { throw "No backup at $Backup; cannot restore." }
        $bytes = [System.IO.File]::ReadAllBytes($Backup)
        if ((Get-Md5 $bytes) -ne $OrigMd5) { throw 'Backup MD5 does not match the known original; not restoring.' }
        if ($DryRun) { Write-Host 'Would restore the original lua.dll.' }
        else {
            [System.IO.File]::WriteAllBytes($Target, $bytes)
            if ((Get-State) -ne 'original') { throw 'Restore verification failed. Keeping wto.dll.' }
            Write-Host 'Restored original lua.dll.'
        }
    }
    if (Test-Path -LiteralPath $WtoDst) {
        if ($DryRun) { Write-Host "Would remove $WtoDst" }
        else { Remove-Item -LiteralPath $WtoDst -Force -Confirm:$false; Write-Host 'wto.dll removed.' }
    }
    return
}

if ($state -eq 'original' -and (Test-Path -LiteralPath $Backup)) {
    if (!(Test-Path -LiteralPath $Backup -PathType Leaf) -or
        (Get-Md5 ([System.IO.File]::ReadAllBytes($Backup))) -ne $OrigMd5) {
        throw 'Existing lua.dll backup is invalid. No files copied.'
    }
}
if (Test-Path -LiteralPath $WtoSrc) {
    $same = (Test-Path -LiteralPath $WtoDst) -and
            ((Get-Md5 ([System.IO.File]::ReadAllBytes($WtoSrc))) -eq (Get-Md5 ([System.IO.File]::ReadAllBytes($WtoDst))))
    if ($same) { Write-Host 'wto.dll: up to date' }
    elseif ($DryRun) { Write-Host "Would copy wto.dll -> $WtoDst" }
    else { Copy-Item -LiteralPath $WtoSrc -Destination $WtoDst -Force; Write-Host 'wto.dll: copied' }
} else {
    Write-Host 'wto.dll: not built yet (run build.ps1), skipped'
}

if ($state -eq 'patched') { Write-Host 'Already patched, nothing to do.'; return }

$bytes = [System.IO.File]::ReadAllBytes($Target)
$patched = [byte[]]$bytes.Clone()
foreach ($p in $Patches) {
    $old = ConvertFrom-Hex $p.Old
    $new = ConvertFrom-Hex $p.New
    if ($old.Length -ne $new.Length) { throw 'Internal error: patch length mismatch.' }
    for ($i = 0; $i -lt $old.Length; $i++) {
        if ($patched[$p.Offset + $i] -ne $old[$i]) {
            throw ('Unexpected byte at 0x{0:X}. Nothing changed.' -f ($p.Offset + $i))
        }
        $patched[$p.Offset + $i] = $new[$i]
    }
}
if ((Get-Md5 $patched) -ne $PatchedMd5) { throw 'Patched image MD5 differs from the expected one. Nothing changed.' }

if ($DryRun) {
    foreach ($p in $Patches) { Write-Host ('Would patch 0x{0:X}: {1} -> {2}' -f $p.Offset, $p.Old, $p.New) }
    return
}

if (-not (Test-Path -LiteralPath $BackupDir)) { New-Item -ItemType Directory -Path $BackupDir | Out-Null }
if (-not (Test-Path -LiteralPath $Backup)) { [System.IO.File]::WriteAllBytes($Backup, $bytes) }
if ((Get-Md5 ([System.IO.File]::ReadAllBytes($Backup))) -ne $OrigMd5) { throw 'Backup verification failed. Nothing changed.' }

[System.IO.File]::WriteAllBytes($Target, $patched)
Write-Host "Patched. lua.dll state: $(Get-State)"
