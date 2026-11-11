# UI test helper for the agent (workstream W6): start the game and take screenshots of its window.
#
#   uitest.ps1 -Start [-GameArgs "--loadgm"]   start the game (self-test userexec must be placed separately)
#   uitest.ps1 -Shot <file.png>                screenshot of the game window
#   uitest.ps1 -Stop                           close the game
# The script never moves the mouse or presses keys: the user forbade input automation (2026-11-11).
param(
    [string]$GameDir = 'D:\Games\Warfare',
    [switch]$Start,
    [string]$GameArgs = '',
    [string]$Shot,
    [switch]$Stop
)

$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
Add-Type @"
using System; using System.Runtime.InteropServices;
public static class WtoUi {
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
  [StructLayout(LayoutKind.Sequential)] public struct POINT { public int X, Y; }
  [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr h, ref POINT p);
  [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
}
"@
[void][WtoUi]::SetProcessDPIAware()

function Get-Game { Get-Process -Name 'warfare' -ErrorAction SilentlyContinue | Select-Object -First 1 }

function Get-Origin($p) {
    $pt = New-Object WtoUi+POINT
    [void][WtoUi]::ClientToScreen($p.MainWindowHandle, [ref]$pt)
    return $pt
}

if ($Start) {
    if (Get-Game) { throw 'The game is already running.' }
    $exe = Join-Path $GameDir 'bin\outrelease\warfare.exe'
    if ($GameArgs) { Start-Process -FilePath $exe -ArgumentList $GameArgs -WorkingDirectory $GameDir | Out-Null }
    else { Start-Process -FilePath $exe -WorkingDirectory $GameDir | Out-Null }
    for ($i = 0; $i -lt 60; $i++) {
        Start-Sleep -Seconds 1
        $p = Get-Game
        if ($p -and $p.MainWindowHandle -ne 0) { break }
    }
    Write-Host "started: $([bool](Get-Game))"
}

$p = Get-Game
if (-not $p) { Write-Host 'game is not running'; return }
if ($Shot) {
    $r = New-Object WtoUi+RECT
    [void][WtoUi]::GetClientRect($p.MainWindowHandle, [ref]$r)
    $o = Get-Origin $p
    $w = $r.R - $r.L; $h = $r.B - $r.T
    if ($w -le 0 -or $h -le 0) { throw 'window has no client area' }
    $bmp = New-Object System.Drawing.Bitmap $w, $h
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.CopyFromScreen($o.X, $o.Y, 0, 0, $bmp.Size)
    $bmp.Save($Shot, [System.Drawing.Imaging.ImageFormat]::Png)
    $g.Dispose(); $bmp.Dispose()
    Write-Host "shot ${w}x${h} at $($o.X),$($o.Y) -> $Shot"
}

if ($Stop) { Stop-Process -Id $p.Id -Force -Confirm:$false; Write-Host 'stopped' }
