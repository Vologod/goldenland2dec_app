# P1-12b — duplicate mask overlays on l6_2_2

Дата: 2026-12-14. Статус: data inspection (не test-pinned), закрывает P1-12b/D-144.

## Наблюдение

На уровне `l6_2_2` записи `BLK_MDSC` содержат повторяющиеся `number` с разными
`(x,y)`:

| number | кол-во | source indices (`LevelMask.index`) | `(x,y)` |
|---|---|---|---|
| 72 | 2 | 60, 67 | 60 = (1912, 800); 67 = (1098, 1170) |
| 68 | 2 | — | разные |
| 5 | 5 | — | разные |
| 29 | 2 | — | разные |

Счётчики 68×2, 5×5, 29×2 — результат разового дампа данных уровня; в тесте
запинен только факт «number 72 встречается дважды с двумя разными source
index» (см. `tests/assets/test_level_loader.cpp`, case
`duplicate mask numbers keep distinct source indices`). Сами числа и координаты
тестом не проверяются.

## Метод

Временный дамп результата `load_level(vfs, "l6_2_2")` (`LevelMask.index/number/x/y`
и `MaskCellGrid.cells[].mask`); скрипт/вывод не коммитились. Данные получены из
штатного загрузчика порта, без запуска оригинального клиента.

## Root cause

`draw_rect_masks` искал overlay **по `number`** и брал первый совпавший entry.
Для `door_to_holl` (number 72, source index 67, `(1098,1170)`) выбирался overlay
первого number-72 (index 60, `(1912,800)`), поэтому открытая дверь рисовалась в
чужой точке / частями. Фикс (D-144/P1-12b) — выбор overlay по исходному
`index`, не по `number`; на уникальных номерах поведение не меняется.
