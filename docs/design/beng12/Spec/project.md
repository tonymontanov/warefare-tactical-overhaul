# Что подтверждено в проекте

> **Архив ТЗ 1.0.** Для доработки карты используйте [рабочее задание](../00-TZ.md) и [проверки текущей версии](../Current/tests.csv).


Проверен исходный срез [tonymontanov/warefare-tactical-overhaul, main, 5adda32](https://github.com/tonymontanov/warefare-tactical-overhaul/tree/5adda320fa9356ab7e2d394384ca30be45f0e57d). Ссылки требуют доступа к репозиторию. Прочитаны отдельные файлы. Сборку и игру не запускали. В этом документе кодовые имена без префикса bg12 встречаются в проекте, имена bg12 и события из таблиц предлагаются для нового уровня.

## Как в «Спасти рядового Али» передают гвардейцев

[Название и missionN2](https://github.com/tonymontanov/warefare-tactical-overhaul/blob/5adda320fa9356ab7e2d394384ca30be45f0e57d/docs/MISSIONS.md) · [Триггеры](https://github.com/tonymontanov/warefare-tactical-overhaul/blob/5adda320fa9356ab7e2d394384ca30be45f0e57d/basis/spawns/missionN2.triggers#L1092-L1134)

Проверена модифицированная missionN2 в репозитории. Из отдельной чистой установки ванильную миссию не извлекали. Сохранить написание quard с q при поиске.

| Где | Наблюдение | Вывод для Бенгази |
|---|---|---|
| basis/spawns/missionN2.spawn | Три записи группы quard78 имеют team=enemy, ai_type=script и reserve=reserve | Разделить владельца, режим ИИ и момент передачи. Не выдавать игроку предварительный обзор |
| ar_inhouse3, GUID 3068 | a_enterBuildingGroup(quard78, house78) | Проверить заселение M в B до первого кадра |
| judgezone, GUID 3914 | При входе usa в zone_judge останавливает группу и назначает royal_family | Не копировать предварительное союзничество. По forces_relations.xml это союзник usa |
| quardnotsee, GUID 3792 | c_killedUnitGroup(quard78, invert) и c_teamInZone(zoneguard, usa, normal), затем a_changeGroupTeam(usa, quard78) | Одна передача существующей группы M при входе в MEET |
| quarddie, GUID 3795 | Отдельная ветка гибели гвардейцев | До передачи M должна оставаться вне боя и пережить любую задержку |
| spawbcrazyarv | Другая линия missionN2 заменяет crazydelta | Не использовать её для M. Замена потеряет идентичность |

**Проектное решение.** Базовый кандидат для M — abandoned. Использовать эту сторону только для скрытой двойки до смены владельца. В basis/scripts/species/forces_relations.xml строки 185 и 250 показывают нейтральное отношение с usa. Проверить и отношения с атакующими. Это гипотеза о видимости в движке. Требуется отдельный тест в игре. Сделать M недоступной до контакта, без возможности увести её, убить случайным огнём или обнаружить как противника. Сравнить начальный обзор с контрольным запуском без M. Если режим abandoned не допускает размещения людей, испытать скрытый резерв другой несоюзной стороны со скриптовым поведением без автоогня и безопасным размещением. При провале оставить дефект открытым. Ранний союзник нарушит замысел.

Разделить вход на два проверяемых триггера по имени A и B1 с общим предохранителем CONTACT. В проекте есть c_unitInZone(зона, имя, normal), c_groupInZone и c_variableOperations, а также a_setVariable, a_stopGroup и a_changeGroupTeam. Не считать c_teamInZone достаточным фильтром от машин. Проверить на стенде, засчитывает ли движок пассажира и какое имя проверяет у сквада. Если засчитывает, сделать MEET доступной только с пешеходной стороны разгрузочной площадки, отделив проезд столбиками, либо перенести точку на пешеходный проход и синхронно обновить схему. Перепроверить одновременный вход. Для D и L1 выделить разные имена и флаги, даже при совпадающем месте встречи.

## Файлы и ограничения

- [Варианты в wto.lua](https://github.com/tonymontanov/warefare-tactical-overhaul/blob/5adda320fa9356ab7e2d394384ca30be45f0e57d/basis/scripts/lua/wto.lua#L453-L566). Выбор M4, ограничения ролей ЧВК, варианты снайперов, MP5K. Упоминание MP5K не подтверждает MP5A2 у людей.
- [squads.xml](https://github.com/tonymontanov/warefare-tactical-overhaul/blob/5adda320fa9356ab7e2d394384ca30be45f0e57d/basis/scripts/species/squads.xml#L951), [humans.xml](https://github.com/tonymontanov/warefare-tactical-overhaul/blob/5adda320fa9356ab7e2d394384ca30be45f0e57d/basis/scripts/species/humans.xml#L8202), [guns.xml](https://github.com/tonymontanov/warefare-tactical-overhaul/blob/5adda320fa9356ab7e2d394384ca30be45f0e57d/basis/scripts/species/guns.xml#L2585), [cars.xml](https://github.com/tonymontanov/warefare-tactical-overhaul/blob/5adda320fa9356ab7e2d394384ca30be45f0e57d/basis/scripts/species/cars.xml#L4082). Номера строк и составы в forces.md. Название на карточке не гарантирует комплектацию.
- [Сборщик mog93](https://github.com/tonymontanov/warefare-tactical-overhaul/blob/5adda320fa9356ab7e2d394384ca30be45f0e57d/tools/editor/mog93.md) показывает раздельную проверку ресурсов и сборку во временный каталог. В tools/editor/mog93_spawn.h создаются отдельные записи бойцов по составу, с общим squad_id. Проверить одновременно записи бойцов, отряда, team и group_name.
- [Рельеф](https://github.com/tonymontanov/warefare-tactical-overhaul/blob/5adda320fa9356ab7e2d394384ca30be45f0e57d/tools/editor/mog93_land.h) и tools/tests/mog93_terrain.hpp — ссылки на метод сверки геометрии, сетки и физики. У mog93 собственные константы размера, смещения Z и берега. Не переносить их в bg12. В tools/editor/mog93_art.cpp изображение транспонируется. Проверить поворот новой миникарты по трём точкам с разными X и Y.
- basis/spawns/mog93.triggers показывает c_unitInZone, a_changeUnitTeam, a_spawnGroupToZone, a_moveUnitToVehicle, a_moveGroupToZone. В missionN2 есть c_killedUnit, a_endMission с victory и failed. Неизвестны точность зон при посадке, момент передачи видимости, включение ИИ, работа крыш, управление повреждением и устойчивость игровых сохранений. Проверять до детальной застройки.

Все примеры относятся к чтению структуры. Не править образцы, общие отношения сторон, кампанию и оружие ради одного уровня.
