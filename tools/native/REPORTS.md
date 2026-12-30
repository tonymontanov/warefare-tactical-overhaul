# Отчёты и сравнение сборок

Перед выполнением команд задайте [рабочие каталоги](../../AGENTS.md#рабочие-каталоги) в PowerShell из корня мода.

`test-engine.ps1` собирает программу C++17 во временном каталоге, запускает её и удаляет сборку. Компилятор задаётся параметром `-Zig`. Команды выполняются из корня проекта в PowerShell. Без выбора режима проходят автономные проверки расчётов, ошибок данных и сравнения архивов. Игра для них не нужна.

```powershell
.\tools\native\test-engine.ps1 -Zig $Zig
.\tools\native\test-engine.ps1 -GameDir $GameDir -Zig $Zig -ReportOnly
.\tools\native\test-engine.ps1 -GameDir $GameDir -Zig $Zig -ReportOnly -Battle
.\tools\native\test-engine.ps1 -GameDir $GameDir -Zig $Zig -Report windows
.\tools\native\test-engine.ps1 -GameDir $GameDir -Zig $Zig -Report shadows -Views
.\tools\native\test-engine.ps1 -GameDir $GameDir -Zig $Zig -PacingAndPhases
```

`-ReportOnly` проверяет последний маршрут, а в сочетании с `-Battle` показывает последний обычный бой. Для подробных данных используйте `-Report` с одним из режимов из таблицы. Входные файлы в `-GameDir` — `wto_log.txt` и необязательный `wto_hardware.log`. Прочерк в таблице означает, что измерений недостаточно.

| Режим | Результат |
|---|---|
| `windows` | Время кадра, фазы, CPU, GPU и координаты камеры по интервалам |
| `passes`, `shadows` | Проходы рендера и подготовка теней |
| `phases`, `pacing` | Пиковый шаг симуляции, составляющие отрисовки или распределение времени кадров |
| `active-samples`, `segments` | Методы и состояния ИИ, этапы обработки сегментов |
| `walk`, `walk-groups`, `bounds`, `inverse` | Обход дерева, группы объектов, границы и обратные преобразования |
| `shadow-samples`, `shadow-prep`, `shadow-stream`, `main-stream` | Отдельные замеры отрисовки теней и передачи геометрии |

`-Views` группирует интервалы одной камеры. Ключ работает самостоятельно и с режимами `windows`, `passes`, `shadows`. Ключ `-PacingAndPhases` выводит оба отчёта подряд и завершает команду с ошибкой при неполном наборе данных.

## Архивы

`compare-builds.ps1` проводит четыре игровых прогона и вызывает сравнение после восстановления штатной DLL. Повторный расчёт по существующему архиву выполняется без запуска игры.

```powershell
.\tools\native\test-engine.ps1 -Zig $Zig -CompareDir (Join-Path $ToolsDir 'benchmarks\079a')
```

В каталоге должны находиться `manifest.json`, `session.json`, `CPP.dll`, `C.dll` и журналы `1-CPP.log`, `2-C.log`, `3-C.log`, `4-CPP.log`. Сравнение проверяет SHA-256 файлов DLL средствами Windows, порядок запусков, режим, версию, привязку потоков и полноту кадров. После успешной проверки программа перезаписывает `results.json` в том же каталоге.
