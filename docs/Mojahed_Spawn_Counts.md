# Моджахедские / талибские отряды — учёт численности

Снимок на 2026-07-16. Задача «увеличить численность на 50–100%» отложена — вернуться сюда позже.

## Типы отрядов (`squads.xml`)

| ID | Людей | RU (locale) | Состав |
|----|------:|-------------|--------|
| `ar_mojahed_01` | 7 | Талибы | AK, PK, RPG, SVD, RPK, AK, AK |
| `ar_mojahed_rpg_squad_01` | 3 | Противотанковый расчёт | AK, RPG, RPG-AT |
| `ar_mojahed_pzrk_squad_01` | 3 | Противовоздушный расчёт | Игла, AK, AK |
| `ar_mojahed_pk` | 3 | Пулемётный расчёт | PK, AK, AK |
| `ar_mojahed_sniper` | 2 | Снайперский расчёт | SVD, AK |

Отдельных squad ID `talib_*` нет: `talib_infantry` / `talib_commando` — voice/skill у AR-отрядов.

---

## Два слоя спавна

1. **`.triggers`** — скриптовые волны (`a_spawnGroupToZone` / `a_spawnUnitToZone`). ID юнита = **3-й** `<Param>`. Счёт точный.
2. **`.spawn`** — начальная расстановка на карте (бинарно). Счёт по подстрокам **приблизительный** (одна сущность может дать несколько совпадений).

Увеличивать численность удобнее через:
- больше вызовов в `.triggers`, и/или
- больше бойцов в составе отряда в `squads.xml`.

---

## Волны в `.triggers` (точные counts)

| Миссия | `ar_mojahed_01` | RPG | ПЗРК | PK | Sniper | Σ |
|--------|----------------:|----:|-----:|---:|-------:|--:|
| a3_region | 12 | 1 | — | — | — | 13 |
| mission11a | 5 | 10 | 1 | 7 | 5 | 28 |
| mission3c | — | 3 | — | 5 | 1 | 9 |
| mission3c2 | — | 1 | 2 | 4 | 2 | 9 |
| missionN2 | 4 | 5 | 1 | 2 | 2 | 14 |
| missionN3 | 1 | 3 | 1 | 2 | 1 | 8 |
| mission_airport | 1 | 15 | 7 | 12 | 10 | 45 |
| mission_camp («Клад») | 7 | 2 | 1 | — | — | 10 |
| mission_xxx | 2 | 7 | 3 | 6 | 7 | 25 |
| region1 | — | — | — | 3 | 1 | 4 |
| **Всего** | **32** | **47** | **16** | **41** | **29** | **165** |

Без mojahed-волн: `intro.triggers`, `mission3a.triggers`.

### Миссия 2 «Клад» — доп. вражеская пехота в triggers (не mojahed)

| unit_id | count |
|---------|------:|
| `ar_infantry_rpg_squad_01` | 8 |
| `ar_infantry_01` | 6 |
| `ar_infantry_heavy_01` | 4 |
| `ar_infantry_light_01` | 1 |
| `ar_merc_ptur_squad_01` | 1 |
| `ar_merc_pzrk_squad_01` | 1 |

---

## Начальная карта `.spawn` (приближ. string hits)

| spawn_file | `_01` | RPG | ПЗРК | PK | Sniper |
|------------|------:|----:|-----:|---:|-------:|
| a3_region.spawn | 41 | — | — | 1 | — |
| intro.spawn | 9 | 1 | — | — | — |
| mission11a.spawn | 70 | 11 | 3 | 15 | 5 |
| mission3a.spawn | 85 | 14 | — | 10 | 7 |
| mission3c.spawn | 124 | 8 | 2 | 39 | 18 |
| mission3c2.spawn | 44 | 3 | 1 | 11 | 5 |
| missionN2.spawn | 148 | 20 | 1 | 32 | 21 |
| missionN3.spawn | 84 | 3 | 2 | 20 | 7 |
| mission_airport.spawn | 37 | 5 | 3 | 6 | 6 |
| mission_camp.spawn | 53 | 6 | — | 3 | — |
| mission_xxx.spawn | 82 | 9 | 2 | 17 | 13 |
| region1.spawn | 89 | 17 | 1 | 14 | — |

---

## Как масштабировать (+50% / +100%)

Пример для triggers `mission_camp`: сейчас 7+2+1 = 10 вызовов mojahed.

| Цель | Примерно |
|------|----------|
| +50% | ~15 вызовов (напр. 10×`_01`, 3×RPG, 2×ПЗРК) |
| +100% | 20 вызовов (14×`_01`, 4×RPG, 2×ПЗРК) |

Либо оставить число отрядов, но увеличить member-слоты в `squads.xml` (7→10–14 у `ar_mojahed_01` и т.д.) — тогда растёт и начальный `.spawn`, и волны.
