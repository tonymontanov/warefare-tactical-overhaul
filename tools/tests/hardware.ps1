# No live GPU or game required.
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot '..\native\hardware.ps1')
function New-TestSample($Raw,$Stamp,$Type='Timer100Ns') {
    [Diagnostics.CounterSample]::new($Raw,0,10000000,10000000,$Stamp,$Stamp,$Type,0)
}
$a = @{cpu0=(New-TestSample 0 10000000 Timer100NsInverse); gpu1=(New-TestSample 0 10000000); gpu2=(New-TestSample 0 10000000)}
$b = @{cpu0=(New-TestSample 2000000 20000000 Timer100NsInverse); gpu1=(New-TestSample 6000000 20000000); gpu2=(New-TestSample 5000000 20000000)}
if ((Get-WtoLoad $a $b) -ne 'gpu3d_peak_pct=60 cpu0=80') { throw 'Check CPU and GPU percentages' }
if ((Get-WtoLoad $b $a) -ne 'gpu3d_peak_pct=-1 cpu=-1') { throw 'Clock reset was accepted' }
if ((Get-WtoLoad @{} $b) -ne 'gpu3d_peak_pct=-1 cpu=-1') { throw 'Missing baseline was accepted' }
$gpu = [pscustomobject]@{}
$gpu | Add-Member ScriptMethod ReadCategory {
    $values = @{}
    foreach ($name in 'pid_12_engtype_3D','pid_123_engtype_3D','pid_12_engtype_Copy') {
        $values[$name] = [pscustomobject]@{InstanceName=$name;Sample=1}
    }
    return @{'Utilization Percentage'=$values}
}
$snapshot = Get-WtoCounterSnapshot 12 $null $gpu
if ($snapshot.Count -ne 1 -or !$snapshot.ContainsKey('pid_12_engtype_3D')) { throw 'PID or engine mismatch' }
foreach ($case in @(@(1,15,15),@(1,255,255),@(1,65535,65535),@(1,85,85),
                    @(1,1,1),@(3,15,3),@(1,12,1),@(-1,15,-1),@(15,15,15))) {
    if ((Get-WtoAffinityTarget $case[0] $case[1]) -ne $case[2]) { throw 'Unexpected affinity change' }
}
$game = [pscustomobject]@{Id=0;MainWindowHandle=[IntPtr]::Zero;ProcessorAffinity=[IntPtr]15;Polls=0;Exited=$false}
$game | Add-Member ScriptMethod WaitForExit { param($ms) $this.Polls++; return $this.Exited }
$game | Add-Member ScriptMethod Refresh {
    if ($this.Polls -eq 2) { $this.MainWindowHandle = [IntPtr]1 }
    if ($this.Polls -eq 3) { $this.ProcessorAffinity = [IntPtr]1; $this.Polls++ }
}
Initialize-WtoAffinity $game 15
if ($game.ProcessorAffinity.ToInt64() -ne 15 -or $game.Polls -ne 4) { throw 'Delayed mask not restored' }
$game.ProcessorAffinity = [IntPtr]3
Initialize-WtoAffinity $game 15
if ($game.ProcessorAffinity.ToInt64() -ne 3) { throw 'Custom mask overwritten' }
$game.Exited = $true
$game.ProcessorAffinity = [IntPtr]1
Initialize-WtoAffinity $game 15
if ($game.ProcessorAffinity.ToInt64() -ne 1) { throw 'Exited process modified' }
$game.Exited = $false
$game.MainWindowHandle = [IntPtr]::Zero
$game.Polls = 100
Initialize-WtoAffinity $game 15
if ($game.Polls -ne 160 -or $game.ProcessorAffinity.ToInt64() -ne 1) { throw 'Window timeout failed' }
Write-Output 'Hardware sampler OK'
