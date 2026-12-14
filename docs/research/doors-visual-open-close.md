# Doors — visual open/close (diagnostic / research)

Дата: 2026-12-14. Статус: open (feature gap, user-reported bug).
Связано: P1-12a/P1-12b (alt-маски, D-143/D-144), `l6_2_2`.

## 1. Симптом

На `l6_2_2` герой прошёл в открытую дверь (walkable), но визуально дверь
остаётся закрытой; ранее — «при проходе отрисовывается частями открытая
дверь». Индексный фикс масок P1-12b (D-144) исправил выбор overlay, но не
арт двери.

## 2. Данные `l6_2_2` (проверено временными dump-инструментами)

SEF doors (`levels/single/l6_2_2/l6_2_2.sef`), `is_opened`:

| door | is_opened | cells | open/close name |
|---|---|---|---|
| door_behind_two_rooms | 0 | door03 | 26/27 |
| door_cand_room | 1 | door04 | 28/29 |
| door_corn_room | 0 | (пусто) | 30/31 |
| door_elektriclamp_room | 0 | door05 | 32/33 |
| door_into_round_table_room | 0 | (пусто) | 34/35 |
| door_lamp_room | 1 | door06 | 36/37 |
| door_to_holl | 1 | door07 | 38/39 |

`script_name` пуст; `literary_name_open/close` — последовательные int (26/27…),
вероятно text/id, не спрайт.

LVL statics (`BLK_SDSC`, 7 шт.; закрытый арт двери):

- `static_1` (1112,1215) — `door_to_holl`;
- `static_2` (1517,596) — `door_lamp_room`;
- `static_3` (1878,800) — `door_cand_room`;
- `static_4` (1853,480) — `door_corn_room`;
- `static_5` (2203,677) — `door_elektriclamp_room`;
- `static_6` (1098,964) — `door_behind_two_rooms`;
- `static_0` (762,1000) — `door_into_round_table_room`.

Триггеры `T9..T23` (`..._to_open_*`/`..._to_close_*`) на дверях.

`layer.jpg` (3200×2400) в районе `door_to_holl` (~1098..1185, 1170..1348)
содержит закрытую дверь; `static_1.csx` — закрытая дверь (60×118).

Alt-маски (`mask_72`): primary — силуэт открытого дверного проёма (alpha-дыра),
alt — сплошная закрытая дверь; alt-бит = closed (D-143). Маски — только
**foreground occlusion** (compose использует пиксели `layer.jpg` для alpha=0),
не RGB-арт двери. Порт рисует statics всегда и не меняет визуал по состоянию;
`DoorRuntime` обновляет только walkable и alt-маску.

## 3. Вывод

- Alt-маски (P1-12a/b) корректны для окклюзии; видимая «закрытая» дверь —
  это **арт двери** (static и/или `layer.jpg`), а не маска.
- Оригинал, по-видимому, анимирует/подменяет **спрайт двери** при open/close
  (door object/entity); `.ssh` (`door_open.ssh`/`door_close.ssh`) — sound
  shaders, не арт. Механизм не извлечён.
- Нужен research `Client.dll`/`Server.dll`: как дверь меняет арт (EF_DOOR
  entity? visibility static? sprite frames?) и какой натив/скрипт это делает.

## 4. Следующий шаг

**P1-12c — door visual open/close (research → implement):**
- static: найти door-render/entity в `Client.dll` (рядом с триггерами дверей),
  проверить, скрывается/подменяется ли `static_*` или рисуется entity-спрайт;
- SEF `script_name`/триггерные скрипты: какой native меняет визуал (кроме
  `SetDoorState`);
- data: для дверей с открытым состоянием сопоставить static/anim/спрайт;
- outcome A/B/C; при A — реализация open/close визуала + тест/visual gate.

## 5. Provenance

Временные dump-инструменты (не коммитятся, `%TEMP%`): `dump_door2`
(`load_level` masks/doors/alt), `dump_objects` (LVL statics/anim/triggers),
`dump_sef_doors` (`parse_sef`), `dump_csx_alpha` (alpha карта маски), crop
`layer.jpg`. `Client.dll` SHA-256
`FBF213B4B820E767A529556D0F7E4D29EE2202E7E39C3E49043F49D55DAB5C16`,
ImageBase `0x12000000`.
