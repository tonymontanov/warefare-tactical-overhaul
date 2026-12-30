#requires -Version 5.1
param(
    [ValidateSet('Install','Play','Uninstall','Prerequisites')]
    [string]$Action='Install',
    [string]$GameDir,
    [switch]$DryRun
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
# The repository also contains lua.dll. Only an actual game has both engine libraries.
function Test-WarfareRoot([string]$Path) {
    (Test-Path -LiteralPath "$Path\basis" -PathType Container) -and
    (Test-Path -LiteralPath "$Path\bin\outrelease\game.dll" -PathType Leaf) -and
    (Test-Path -LiteralPath "$Path\bin\outrelease\logic.dll" -PathType Leaf)
}
$nested=$false
if (Test-WarfareRoot $root) {
    # Never deploy or restore from a source tree already merged with the game.
    $GameDir=$root
} elseif (!$GameDir) {
    $GameDir=Split-Path -Parent $root
    $nested=Test-WarfareRoot $GameDir
    if (!$nested) {
        Add-Type -AssemblyName System.Windows.Forms
        $picker=New-Object Windows.Forms.FolderBrowserDialog
        $picker.Description='Выберите папку Warfare с подпапками basis и bin'
        $picker.ShowNewFolderButton=$false
        try {
            if ($picker.ShowDialog() -ne 'OK') { throw 'Выбор папки отменён.' }
            $GameDir=$picker.SelectedPath
        } finally { $picker.Dispose() }
    }
}
$GameDir=(Get-Item -LiteralPath $GameDir).FullName
if (!(Test-WarfareRoot $GameDir)) { throw 'Выберите папку установленной игры Warfare с каталогами basis и bin.' }
$direct=$GameDir -eq $root
if ($direct -and $Action -eq 'Uninstall') {
    throw 'Файлы мода скопированы в папку игры. Автоматический откат недоступен. Восстановите свою копию или переустановите игру в пустой каталог.'
}
if (Get-Process warfare,warfare_editor -ErrorAction SilentlyContinue) { throw 'Сначала закройте игру и редактор.' }
$bin=Join-Path $GameDir 'bin\outrelease'
$native=Join-Path $PSScriptRoot 'native\install.ps1'
$deploy=Join-Path $PSScriptRoot 'deploy.ps1'
Write-Host "Warfare — $GameDir"
if ($Action -eq 'Uninstall') {
    if ((Test-Path -LiteralPath "$bin\wto.dll") -and !(Test-Path -LiteralPath "$GameDir\_wto_native\lua.dll.orig")) {
        throw 'Нет резервной копии Lua. Сторонняя библиотека wto.dll оставлена на месте.'
    }
    & $native -GameDir $GameDir -Restore -DryRun
    & $deploy -GameDir $GameDir -Restore -DryRun
    if (!$DryRun) {
        & $deploy -GameDir $GameDir -Restore
        & $native -GameDir $GameDir -Restore
        Write-Host 'Откат по журналу завершён. Папку мода можно убрать.'
    }
    return
}
$sys=if ([Environment]::Is64BitOperatingSystem) { "$env:windir\SysWOW64" } else { "$env:windir\System32" }
function Test-RuntimeFile($file) {
    (Test-Path -LiteralPath "$bin\$file" -PathType Leaf) -or (Test-Path -LiteralPath "$sys\$file" -PathType Leaf)
}
$missing=@()
if (!(Test-RuntimeFile 'PhysXLoader.dll')) { $missing+='PhysX\PhysX_8.04.25_SystemSoftware.exe' }
if (!(Test-RuntimeFile 'd3dx9_30.dll') -or !(Test-RuntimeFile 'd3dx9_33.dll')) { $missing+='DirectX9\DXSETUP.exe' }
if (!(Test-RuntimeFile 'msvcr80.dll') -and !(Test-Path "$env:windir\WinSxS\x86_microsoft.vc80.crt_*\msvcr80.dll")) {
    $missing+='VCRedist\vcredist_x86.exe'
}
if ($missing.Count) { Write-Warning "Возможны недостающие компоненты. Запустите Prerequisites.cmd. $missing" }
else { Write-Host 'Найдены библиотеки PhysX, DirectX 9 и Visual C++ x86.' }
if ($Action -eq 'Prerequisites') {
    $packages="$root\Prerequisites\local"
    if (!(Test-Path -LiteralPath "$packages\DirectX9\DXSETUP.exe")) {
        if ($DryRun) { $packages="$GameDir\Support" }
        else { & "$root\Prerequisites\collect.ps1" -GameDir $GameDir }
    }
    foreach ($line in [IO.File]::ReadAllLines("$root\Prerequisites\SHA256SUMS.txt")) {
        $hash,$file=$line -split '  ',2
        if ((Get-FileHash -LiteralPath "$packages\$file" -Algorithm SHA256).Hash -ne $hash) { throw "Проверьте комплект Warfare. Не совпадает $file" }
    }
    Write-Host "Комплект проверен — $packages"
    foreach ($file in $missing) {
        if (!$DryRun -and (Read-Host "Запустить $file ? [Y/N]") -eq 'Y') {
            $process=Start-Process -FilePath "$packages\$file" -WorkingDirectory (Split-Path "$packages\$file") -Wait -PassThru
            if ($process.ExitCode -notin 0,3010) { throw "Установщик $file завершился с кодом $($process.ExitCode)" }
        }
    }
    return
}
$known=@{ 'game.dll'='ac10071cf5416439402f69bdd1993b55'; 'logic.dll'='0ac6ea684ff82e5d31ebb45b7550466d' }
foreach ($file in $known.Keys) {
    if ((Get-FileHash -LiteralPath "$bin\$file" -Algorithm MD5).Hash -ne $known[$file]) { throw "Неподдерживаемая версия $file" }
}
if (!(Test-Path -LiteralPath "$bin\warfare.exe" -PathType Leaf)) { throw 'Не найден warfare.exe.' }
if (!$direct -and (Test-Path -LiteralPath "$bin\wto.dll") -and !(Test-Path -LiteralPath "$GameDir\_wto_native\lua.dll.orig")) {
    throw 'Установка без резервной копии Lua. Для запуска используйте Play_Tactical_Overhaul.cmd в корне игры. Для установки с откатом нужна чистая копия Warfare.'
}
if ($direct -or $Action -eq 'Install') {
    foreach ($asset in 'basis\scripts\lua\wto.lua','basis\scripts\species\voices.xml','basis\scripts\species\squads.xml','bin\outrelease\warfare.exe','bin\outrelease\wto.dll') {
        if (!(Test-Path -LiteralPath "$root\$asset" -PathType Leaf)) { throw "Неполная распаковка. Нет файла $asset" }
    }
}
if ($direct) {
    if ((Get-FileHash -LiteralPath "$bin\lua.dll" -Algorithm MD5).Hash -ne '91d015d88d5513f90cfe751efb055400') {
        throw 'Скопируйте bin\outrelease\lua.dll из архива мода с заменой.'
    }
    Write-Host 'Мод уже скопирован в корень игры. Запуск через Play_Tactical_Overhaul.cmd. Автоматический откат недоступен.'
    if ($Action -eq 'Install') { return }
}
$play=Join-Path $PSScriptRoot 'native\play.ps1'
if ($Action -eq 'Play' -and $nested -and !(Test-Path -LiteralPath "$bin\wto.dll")) {
    # GitHub ZIP extracted intact into Warfare. Run the normal installer once.
    Write-Host 'Первый запуск из подпапки Warfare. Устанавливаю мод с резервным копированием.'
    & $PSCommandPath -Action Install -GameDir $GameDir -DryRun:$DryRun
    if ($DryRun) { return }
}
if ($Action -eq 'Play') {
    if (!(Test-Path -LiteralPath "$bin\wto.dll") -or
        (Get-FileHash -LiteralPath "$bin\lua.dll" -Algorithm MD5).Hash -ne '91d015d88d5513f90cfe751efb055400') {
        throw 'Сначала запустите Install.cmd.'
    }
    if (!$DryRun) {
        . "$PSScriptRoot\native\hardware.ps1"
        $game=Start-Process -FilePath "$bin\warfare.exe" -WorkingDirectory $GameDir -WindowStyle Normal -PassThru
        try { Initialize-WtoAffinity $game ([Diagnostics.Process]::GetCurrentProcess().ProcessorAffinity.ToInt64()) }
        catch { Write-Warning $_ }
        finally { $game.Dispose() }
    }
    return
}
Write-Host 'Проверяю установку и локальные правки…'
$plan=& $play -GameDir $GameDir -DryRun 3>&1 6>&1
$warnings=@($plan | Where-Object { $_ -is [Management.Automation.WarningRecord] })
if ($warnings.Count) { $warnings | ForEach-Object { Write-Warning $_ }; throw 'Установка остановлена до замены файлов. Проверьте предупреждения.' }
if ($DryRun) { $plan; return }
& $play -GameDir $GameDir -NoLaunch
Write-Host 'Мод установлен. Запустите Play_Tactical_Overhaul.cmd.'
