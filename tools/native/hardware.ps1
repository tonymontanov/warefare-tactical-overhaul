# Windows PowerShell 5.1. Sample outside Warfare, without elevation.
function Get-WtoCounterSnapshot([int]$GameId, $Cpu, $Gpu) {
    $snapshot = @{}
    if ($Cpu) {
        try {
            $values = $Cpu.Category.ReadCategory()[$Cpu.Name]
            foreach ($entry in $values.Values) {
                if ($entry.InstanceName -match '^\d+$') { $snapshot["cpu$($entry.InstanceName)"] = $entry.Sample }
            }
        } catch { Write-Verbose $_ }
    }
    if ($Gpu) {
        try {
            $values = $Gpu.ReadCategory()['Utilization Percentage']
            foreach ($entry in $values.Values) {
                if ($entry.InstanceName -like "pid_${GameId}_*engtype_3D") { $snapshot[$entry.InstanceName] = $entry.Sample }
            }
        } catch { Write-Verbose $_ }
    }
    return $snapshot
}

function Get-WtoLoad([hashtable]$Before, [hashtable]$After) {
    $gpu = -1
    $cores = @()
    foreach ($key in ($After.Keys | Sort-Object)) {
        if (!$Before.ContainsKey($key)) { continue }
        $a = $Before[$key]
        $b = $After[$key]
        if ($b.TimeStamp100nSec -le $a.TimeStamp100nSec -or $b.RawValue -lt $a.RawValue) { continue }
        $v = [Math]::Round([double][Diagnostics.CounterSample]::Calculate($a,$b),1)
        if ($key -like 'cpu*') { $cores += "$key=$v" }
        elseif ($v -gt $gpu) { $gpu = $v }
    }
    if (!$cores.Count) { $cores = @('cpu=-1') }
    return "gpu3d_peak_pct=$gpu $($cores -join ' ')"
}

function Get-WtoAffinityTarget([long]$Current, [long]$Allowed) {
    # Only expand the observed CPU0-only mask. Keep custom restrictions intact.
    if ($Current -eq 1 -and $Allowed -gt 1 -and ($Allowed -band 1)) { return $Allowed }
    return $Current
}

function Initialize-WtoAffinity($Game, [long]$Allowed) {
    # Only the just-launched process. Wait for startup, then write at most once.
    if ($Allowed -le 1 -or !($Allowed -band 1)) { return }
    for ($i = 0; $i -lt 60; $i++) {
        if ($Game.WaitForExit(250)) { return }
        $Game.Refresh()
        if ($Game.MainWindowHandle -eq [IntPtr]::Zero) { continue }
        $current = $Game.ProcessorAffinity.ToInt64()
        $target = Get-WtoAffinityTarget $current $Allowed
        if ($target -ne $current) {
            $Game.ProcessorAffinity = [IntPtr]$target
            $Game.Refresh()
            $actual = $Game.ProcessorAffinity.ToInt64()
            Write-Host "Warfare PID $($Game.Id) affinity $current -> $actual"
            if ($actual -ne $target) { Write-Warning 'Processor affinity did not change as expected' }
            return
        }
        if ($current -ne $Allowed -or $i -ge 11) { return }
    }
}

function Watch-WtoHardware([Diagnostics.Process]$Game, [string]$Log, [string]$Graphics) {
    $cpu = $gpu = $null
    foreach ($pair in @(@('Processor','% Processor Time'),@('Процессор','% загруженности процессора'))) {
        try {
            $cat = [Diagnostics.PerformanceCounterCategory]::new($pair[0])
            if ($cat.CounterExists($pair[1])) {
                $cpu = @{Category=$cat;Name=$pair[1]}
                break
            }
        } catch { Write-Verbose $_ }
    }
    try { $gpu = [Diagnostics.PerformanceCounterCategory]::new('GPU Engine') } catch { Write-Verbose $_ }
    $id = $Game.Id
    $prev = Get-WtoCounterSnapshot $id $cpu $gpu
    while (!$Game.WaitForExit(2000)) {
        $Game.Refresh()
        if ($Game.HasExited) { break }
        $mb = [Math]::Round($Game.PrivateMemorySize64 / 1MB,1)
        $mask = try { $Game.ProcessorAffinity.ToInt64() } catch { -1 }
        $next = Get-WtoCounterSnapshot $id $cpu $gpu
        $load = Get-WtoLoad $prev $next
        $prev = $next
        $stamp = Get-Date -Format 'yyyy-MM-dd HH:mm:ss'
        [IO.File]::AppendAllText($Log,"$stamp pid=$id graphics=$Graphics affinity=$mask private_mb=$mb $load`r`n")
    }
}
