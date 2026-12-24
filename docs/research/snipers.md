# 0.112 · Снайперские винтовки

23 декабря 2026 года. [Актуальные девять винтовок в трёх ракурсах](https://github.com/tonymontanov/warefare-tactical-overhaul/blob/ca50cbc5d6049832f8f06eeebcef368a67c49d82/docs/framework/research/weapons/snipers.png).

В сравнительных листах ниже сверху показана сетка из
`7a2ff70`, снизу новая. Это рендеры MLD с игровыми текстурами вне движка.
Слева вид сбоку, в центре вид с торца, справа вид под углом.
Масштаб подогнан под размеры поля. Отдельно проверять в игре нужно хват
в трёх стойках и совпадение вспышки со срезом ствола.

## [М-21 и SDM-R](https://github.com/tonymontanov/warefare-tactical-overhaul/blob/a266e2842760c66d5dec9588988c6f749d1f8f0b/docs/framework/research/snipers-wto_m21.png)

У М-21 изменены гребень и шейка деревянной ложи, ствольная накладка,
кронштейн прицела, корпус оптики и мушка. Посадка, наклон и видимая длина
магазина сверены по [снимку трёх винтовок с установленными магазинами](https://www.snipershide.com/shooting/attachments/img_2104-jpg.7433958/).

У SDM-R сохранены приклад и коробка от принятой М-16. Добавлены длинное
цевьё с четырьмя планками, тяжёлый ствол и сложенные сошки. На сравнении
сверху по ссылке остался промежуточный вариант с ACOG. По просьбе автора
на SDM-R поставлен длинный оптический прицел на двух отдельных кольцах.
У `inf_m16lcu` собственная сетка `wto_sdmr.mld`. У `wto_inf_m16_opt`
осталась прежняя [М-16 с ACOG](https://github.com/tonymontanov/warefare-tactical-overhaul/blob/ca50cbc5d6049832f8f06eeebcef368a67c49d82/docs/framework/research/weapons/rifles.png) в `wto_m16_acog.mld`.

## СВД у противника

Классическая [СВД с ПСО-1](https://cdn.rockislandauction.com/dev_cdn/84/660.jpg)
имеет деревянный приклад с двумя вырезами, накладки с окнами и боковое
крепление прицела. В `guns.xml` у `inf_svd` своя модель `wto_svd.mld`.
У `inf_svdm` сохранена `svd.mld`. Оружие, патроны и параметры стрельбы
обеих записей остались раздельными.

У `ar_infantry_01_svd` и `ar_mojahed_03_svd` прежняя винтовка входила
в сетку тела. Из ближних и дальних моделей убраны только её части.
При проверке в игре отдалить камеру от каждого бойца, затем приблизить.
Должна быть видна одна СВД. При выстреле вспышка ожидается у среза ствола.

## [М-24 и «Магнум»](https://github.com/tonymontanov/warefare-tactical-overhaul/blob/85e0e5f/docs/framework/research/snipers-m24.png)

У [М-24](https://www.proxibid.com/lotinformation/49409888/remington-m24-sws-sniper-rifle)
цельная тёмная ложа, регулируемый затыльник и сложенные сошки.
У «Магнума» сквозное отверстие под большой палец, отдельная щека и короткий
магазин. За ориентир взято [семейство Accuracy International AW под .338 Lapua](https://www.snipershide.com/shooting/threads/wts-accuracy-international-97-sm-338-lapua-mag-green-1-5-chassis.7223479/).
Точная модификация в игре не указана.

## [СВДМ, ОСВ-96 и Barrett M99](https://github.com/tonymontanov/warefare-tactical-overhaul/blob/85e0e5f/docs/framework/research/snipers-svd.png)

У [СВДМ](https://www.imfdb.org/images/5/5f/SVDM.jpg) переработаны рамочный
приклад, накладки, профиль магазина и оптика. У [ОСВ-96](https://war-russia.info/images/72/OSV96.jpg)
выделены шарнир, перфорированное цевьё и длинная свободная часть ствола.
У однозарядной [Barrett M99](https://dealer.nioa.co.nz/ts1691021203/images/rp_800x800/Product/6281/default)
изменены форма корпуса, положение рукояти затвора, сошки и дульный тормоз.

## Q Mini Fix

Возвращён файл `basis/models/other/wto_qmf.mld` из `d35801e`.
Он исключён из генератора. Проверка сверяет SHA-256 исходного MLD
и наличие обеих текстур `qmf.dds` и `qmf_s.dds`.
