# Оружие пехоты · 23 декабря 2026

[Автоматы и пистолеты-пулемёты](https://github.com/tonymontanov/warefare-tactical-overhaul/blob/ca50cbc5d6049832f8f06eeebcef368a67c49d82/docs/framework/research/weapons/rifles.png) · [Пулемёты](https://github.com/tonymontanov/warefare-tactical-overhaul/blob/ca50cbc5d6049832f8f06eeebcef368a67c49d82/docs/framework/research/weapons/machineguns.png) · [Снайперские винтовки](https://github.com/tonymontanov/warefare-tactical-overhaul/blob/ca50cbc5d6049832f8f06eeebcef368a67c49d82/docs/framework/research/weapons/snipers.png) · [Гранатомёты](https://github.com/tonymontanov/warefare-tactical-overhaul/blob/ca50cbc5d6049832f8f06eeebcef368a67c49d82/docs/framework/research/weapons/launchers.png)

Ссылки открывают снимки в GitHub. Для локальной сборки выполните `powershell -NoProfile -ExecutionPolicy Bypass -File tools/editor/models.ps1 -Mode weapon_sheets -Write` из корня проекта. Листы появятся в `docs/research/weapons/`.

На четырёх листах 41 вариант в трёх ракурсах. Рендер сделан из игровых MLD с текстурами вне движка. Каждая ячейка масштабируется отдельно. Для сравнения общей длины соседних моделей нужен общий масштаб.

## Что показал первый просмотр

Лучшие оценки получили модели, которые можно узнать даже по просветам в силуэте. У «Магнума» это окно под большой палец, у СВД — рамка приклада, у М-60 — переход от широкой коробки к короткому прикладу. В слабых моделях я слишком часто переносил габариты одного образца на другой. Например, у MP5A2 оставалась длина HK 41, а ММ-1 делил модель с дробовиком Striker. Добавление мелких деталей сохраняло эти ошибки.

В этом проходе форма проверялась от крупных частей к мелким. В профиле важны доля приклада в общей длине, наклон магазина, положение рукояти и свободная часть ствола. С двух противоположных сторон видны толщина коробки, крепления прицелов, разнос сошек и просветы.

| По оценке автора до правки | Что сделано |
|---|---|
| Очень хорошо · 12 | Сохранены М-60, пять реактивных образцов, SDM-R, М-21, М-24, «Магнум», СВД и СВДМ. |
| Хорошо · 12 | М-4 и М-16 получили разные линии прикладов и цевья, М-240 и М-249 — собственные кожухи, короба и рукояти. Включены все четыре варианта с оптикой. У ОСВ-96 проработаны шарнир, опоры и сквозные окна тормоза, у M99 — шасси, затыльник и затвор. У М-79 исправлена ложа, у М-320 — выдвижной приклад, передняя рукоять и рамка прицела. |
| Нормально · 4 | У АК-101 и ПКМ с оптикой и без неё заново построены приклады, ствольные коробки и узлы подачи. |
| Остальные · 12 | Пересобраны HK 41 и РПК-74М с оптикой и без неё, MP5K, MP5A2, АС «Вал», АКС-74У, АК-47, ПК, РПК-74 и ММ-1. Бакелит магазина РПК-74 темнее деревянного приклада. |
| Отдельное решение автора · 1 | Для Q Mini Fix модель, привязка и обе текстуры совпадают с `d35801e`. |

## Что проверять в игре

- У обычной пехоты, ополчения и вооружённых гражданских с АК-47, ПК и РПК-74 при приближении и удалении камеры должно оставаться одно оружие. Проверить левую ладонь и высоту оружия у мужчин-гражданских при переходе на LOD1. У 12 персонажей удалены встроенные части обеих сеток.
- У гренадера с ММ-1 видны отдельные каморы барабана. У Striker осталась прежняя модель. При переключении на основное оружие проверить руки и положение вспышки. У MP5A2 вспышка должна совпадать с новым срезом ствола.
- При сравнении обычной версии и версии с оптикой проверить высоту прицела и хват. SDM-R и М-16 с ACOG остаются независимыми.

В [инструкции по сборке](../../../tools/editor/MODELS.md) перечислены проверки. Они не оценивают сходство с фотографией и не воспроизводят смену оружия в бою. Параметры урона, темпа стрельбы и цен сохранены.

## Фотографии для сверки силуэта

- [М-4](https://cdn.rockislandauction.com/dev_cdn/5016/529.jpg), [М-16](https://cdn.rockislandauction.com/dev_cdn/4097/284.jpg), [М-249](https://www.shootingillustrated.com/media/3rzff4z2/saw.jpg), [М-240](https://www.americanrifleman.org/media/kedkn3xf/fn-gets-9-million-contract.jpg).
- [АК-47](https://modernfirearms.net/wp-content/uploads/2010/10/ak47-59-1.jpg), [АК-101](https://www.militaryfactory.com/smallarms/imgs/lrg/kalashnikov-ak101.jpg), [ПК](https://www.imfdb.org/images/d/d5/Pk_machine_gun.jpg), [РПК-74М](https://www.imfdb.org/images/archive/e/e8/20210117225539%21Rpk74m.jpg).
- [HK 41](https://www.rockislandauction.com/detail/4096/629/preban-german-heckler-kochsaco-hk41-semiautomatic-rifle), [MP5K](https://commons.wikimedia.org/wiki/File%3AMP5K_Submachine_Gun_%287414624602%29.jpg), [АС «Вал»](https://commons.wikimedia.org/wiki/File%3AAS_Val_%28541-03%29_noBG.png), [ОСВ-96](https://war-russia.info/images/72/OSV96.jpg), [Barrett M99](https://www.rockislandauction.com/detail/77/780/barrett-model-99-bolt-action-rifle-in-50-bmg-with-scope).
- [М-79](https://www.rockislandauction.com/detail/4091/3440/trw-m79-blooper-shoulder-fired-grenade-launcher-class-iiinfa), [ММ-1](https://pikabu.ru/story/granatomet_hawk_mm1_ssha_11326353), [М-320](https://247wallst.com/military/2025/01/01/this-gun-is-a-us-army-favorite/).
