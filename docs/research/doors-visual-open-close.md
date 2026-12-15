# Doors — visual open/close (research)

Дата: 2026-12-14 (диагностика), 2026-12-15 (research complete).
Статус: **research complete — Outcome A (механизм извлечён)**.
Связано: P1-12c (эта задача), P1-12a/P1-12b (D-143/D-144), `l6_2_2`, D-145.

## 1. Симптом

На `l6_2_2` герой прошёл в открытую дверь (walkable), но визуально дверь
остаётся закрытой; ранее — «при проходе отрисовывается частями открытая
дверь». Индексный фикс масок P1-12b (D-144) исправил выбор overlay, но не
арт двери.

## 2. Данные `l6_2_2`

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

`script_name` пуст у всех; `is_inversed` отсутствует; `literary_name_open/close`
— id строк. LVL `BLK_TDSC`: 30 триггеров, в т.ч. `T9..T23` в точках дверей
(`number` = 9..23 → `bitmaps/triggers/trigger_<number>.csx`).

LVL `BLK_DOOR` (`l6_2_2.lvl`, 7 записей, 6 строк на запись: `name`,
`open_trigger`, `close_trigger`, `cg_group`, `alt_group`, `static_name`):

| door | cg group (cells) | alt group (cells) | static (x,y) |
|---|---|---|---|
| door_into_round_table_room | cg_round_table_room (11) | alt_round_table_room (160) | L6_2_2_static_0 (762,1000) |
| door_behind_two_rooms | cg_beh_two (12) | alt_beh_two (220) | L6_2_2_static_6 (1098,964) |
| door_to_holl | cg_to_holl (10) | alt_to_holl (133) | L6_2_2_static_1 (1112,1215) |
| door_lamp_room | cg_lamp_room (11) | alt_lamp_room (240) | L6_2_2_static_2 (1517,596) |
| door_cand_room | cg_cand_room (12) | alt_cand_room (180) | L6_2_2_static_3 (1878,800) |
| door_corn_room | cg_corn_room (7) | alt_corn_room (126) | L6_2_2_static_4 (1853,480) |
| door_elektriclamp_room | cg_elektriclamp_room (7) | alt_elektriclamp_room (160) | L6_2_2_static_5 (2203,677) |

LVL `BLK_SDSC` (7 записей): все `param1=1`, `param2=2`, `x/y` как в таблице,
`number` = 0..6; `static_1.csx` — закрытая дверь (60×118, 4070 opaque px).

Важные факты, уточняющие прежнюю диагностику:

- `layer.jpg` в районе `door_to_holl` содержит **открытый дверной проём**
  (тёмный интерьер), а не закрытую дверь: crop `(1090,1180,1190,1350)`
  показывает пустой проём; наложение `static_1.csx` в `(1112,1215)` даёт
  закрытую дверь. Т.е. закрытый арт — `static_*`, открытый — фон.
- `trigger_15.csx`/`trigger_16.csx` и др. — **белые силуэты** (alpha-маска
  1011/3217 opaque px), а не цветной арт двери (см. §3.3).
- `alt_*` группы — это **отдельные** группы клеток (площадь комнаты),
  отличные от `cg_*` (проём, 7–12 клеток): `alt` = 126–240 клеток.

## 3. Механизм оригинала (`Client.dll`)

SHA-256 `Client.dll`
`FBF213B4B820E767A529556D0F7E4D29EE2202E7E39C3E49043F49D55DAB5C16`,
ImageBase `0x12000000`. `Server.dll` SHA-256
`418E256063748F2E90DB35AE7C6ABE6EAC401FB86908CB5F27EBF565A21CC837`.
`GoldenLand.exe` SHA-256
`7854019E6C0A6C2BFDE6425C5799AFCA654D174A31CDAA7A624C3E17842109FF`.
Подтверждено `llvm-objdump -d`; декомпилятор — только как наводка.

### 3.1 Класс двери (`EF_DOOR`, тип `0x20`) в Client

- Фабрика `FUN_120c1ef8(type)` (`RVA 0xc1ef8`): тип `0x20` → `calloc` `0x3ec`
  байт + ctor `FUN_12039410` (`RVA 0x39410`).
- Ctor `0x12039410`: vtable `0x12125d08` (слоты: `0` dtor `0x12037d58`,
  `1` init `0x12038d94`, `2` update `0x12039190`, `3` hit-test `0x120391f0`,
  `4` mouse `0x12039244`, `5` dtor `0x120395d8`). Ctor грузит sound-handles
  `door_open.ssh`/`door_close.ssh` (`0x12125d20`/`0x12125d30` → глобалы
  `0x1211094c`/`0x12110948` через `0x120c01e4`).
- Клиентская сущность создаётся `FUN_120c6130(manager, record)` (`RVA 0xc6130`):
  `factory(record[4] & 0x3e)` → `vtable[+4](record)` (init). `record` — тело
  server-сущности без vptr: `record+0x10` = type (`+0x14` server entity),
  `record+0x20` = `is_opened` (`server +0x24`), `record+0x24` = `is_inversed`
  (`server +0x28`), `record+0x28/+0x2c` = id`literary_name_open/close`.
  Базовый init `0x120c20cc` копирует `record[0..0x38]` в `this+4..0x3c`
  (т.к. `this+0x14 = record+0x10 = type`).
- Init `0x12038d94`:
  - `rec = world[+0x2c]([this+8])` — LVL `BLK_DOOR` запись двери
    (world vtable `0x484a00`, `+0x2c` = `0x427ed4`: `world+0x24154 + i*0x630`;
    строки в записи — 6 × `0x108` байт: len+260, chars на `+0x04/+0x10c/`
    `+0x214/+0x31c/+0x424/+0x52c`).
  - open/close trigger names (`rec+0x10c`/`+0x214`) →
    `world[+0xc]` (map `world+0x3d57c`, имя→индекс TDSC-триггера) →
    `world[+0x1c]` (trigger record `world+0x334 + idx*0x114`: `+0x108` x,
    `+0x10c` y, `+0x110` номер `trigger_%d.csx`) →
    `world[+0x34]` (массив загруженных trigger-CSX `[world+0x3d564]`,
    stride `200`) + номер.
  - alt-group name (`rec+0x424`, 5-я строка) → `world[+0x18]` (map
    `world+0x3d5bc`, имя cell group → id) → `[this+0x194]`.
  - static name (`rec+0x52c`, 6-я строка) → `world[+0x10]` (map
    `world+0x3d59c`, имя static → индекс) → `world[+0x24]`
    (static record `world+0x9d44 + idx*0x118`) → `[this+0x1a0]` = указатель на
    слово `flags` (record+0).
  - cg-group name (`rec+0x31c`, 4-я строка) → id → `world[+0x30]`
    (cell group struct `world+0x3cd5c + id*8`: count + cells) → средние
    координаты клеток → `[this+0x3c0] = avg_x*12+6`,
    `[this+0x3c4] = avg_y*9+4`; `[this+0x3e4]/[this+0x3e8]` — точка звука.
  - эффективное состояние: `s = is_opened`; если `is_inversed != 0`:
    `s = (s == 0)`; в конце — `FUN_12038d38(this, s != 0)`.
- Применение состояния `FUN_12038d38(this, open)` (`RVA 0x38d38`):
  - **alt-маски**: `FUN_1202b4b0(DAT_121103e0, [this+0x194], enable)` где
    `open ? 0 : 1`: для клеток **alt-группы** (`x>>1, y>>1` → chunk-клетка),
    для каждого subcell с `mask != -1` и `desc.flags & 1`: closed → `|0x40000000`,
    open → `|0x40000000; ^= 0x40000000` (снятие). Это именно `alt_*` группа,
    не `cg_*`.
  - **визуал static**: `open`: `[static_flags] &= ~2` (скрыть), `closed`:
    `[static_flags] |= 2` (показать). Указатель `[this+0x1a0]`.
  - **текущий триггер/подпись**: open → open trigger index/handle + open
    literary name; closed → close; `[this+0x3e0] = open`.
- Update `FUN_12039190` (`RVA 0x39190`): читает `[this+0x24]`/`[this+0x28]`,
  считает эффективное состояние; если оно != `[this+0x3e0]` — играет звук
  `0x120c02a0(DAT_12110f18, open?door_open.ssh:door_close.ssh, +0x3e4, +0x3e8)`
  и вызывает `FUN_12038d38(this, new_state)`. `+0x3e0` — последнее
  применённое состояние.

### 3.2 Рендер статиков — арт закрытой/открытой двери

`FUN_1202d53c` (`RVA 0x2d53c`), pass статиков:

- `count = world[+0x40]` (`0x427eac` = `[world+0x1b544]`, SDSC count);
- `rec = world[+0x24](i)` (`0x427f1c` = `world+0x9d44 + i*0x118`);
- пропуск, если `rec+0x114 == -1`;
- `flags = *(uint*)rec`; **рисовать только если `(flags & 1) && (flags & 2)`**;
- `mode = flags & 0xffff0000` (значение `0x20000` → `FUN_12015d38(...,1)`);
- blit `statics[number]` (`static_<number>.csx`, `number = rec+0x114`) в
  top-left `(rec+0x10c, rec+0x110)`; данные `l6_2_2`: `static_1` (60×118) в
  `(1112,1215)`.

Хост-парсер `BLK_SDSC` (`GoldenLand.exe` `0x426b07`, ветка LVER `0x10003`
`0x426c26`): запись = `u32 flags = param1 | (param2<<16)` (первый u32),
`u32 number`, `i32 x`, `i32 y`, строка; `flags` пишется в `rec+0`, `number` —
в `rec+0x114`. Т.о. **бит 1 `flags` = видимость**, ей управляет дверь:
closed → `|=2` (закрытая дверь видна), open → `&=~2` (виден фон = открытый
проём). Бит 0 (`param1 & 1`) и `param2=2` — режим blit/наличие.

Корпус (`levels/lvl/*.lvl`, 175 файлов): 309 статиков; `param1=1` 239,
`param1=3` 70; `param2=2` 309/309. 226 `BLK_DOOR` записей, 225 ссылаются на
статик (1 missing — `l9_2_1` `door_closet`/`__NOT_DEFINED__`, см. P6a11);
из них 221 static с `param1=1` (скрыт до closed) и 5 с `param1=3`. SEF
дверей 201 (98 `is_opened=1`), все резолвятся; 96 открытых → static
`param1=1` (при load `&=~2`), 2 открытых → `param1=3` (тоже `&=~2`).

Порядок: хост добавляет статики в **файловом порядке** (count растёт по
`world+0x1b544`), клиент рисует `i = 0..count-1`. В `l6_2_2` номера идут
`0,1,4,5,3,6,2` (не отсортированы); порт сортирует по `number` — отличие
(см. §4).

### 3.3 EF_DOOR в pass 7 — только hover-подсветка

`FUN_1202e148` (pass 7) для `(entity+0x14 & 0x3e) == 0x20` вызывает
`FUN_1202e1fc(entity+0x3bc)`:

- если `*(int*)(entity+0x3bc) == 0` — ничего не рисует;
- иначе `trig = world[+0x1c]([entity+0x3c8])` (trigger record выбранного
  open/close триггера), рисует `trigger_<trig+0x110>.csx` (массив
  `[renderer+0x97d8]` stride 200) в `(view_x + trig+0x108, view_y + trig+0x10c)`,
  режим `[entity+0x3cc]` (init=1 alpha), alpha `[entity+0x3d4]`.
- `+0x3bc`/`+0x3d4` меняет mouse-handler `FUN_12039244`: hit-test
  `FUN_120391f0` по bbox `(trig+0x108, trig+0x10c)` + размерам спрайта
  (`+0xb4/+0xb8`) + alpha-проверка `0x12015ab0`; при наведении `+0x3bc=1`
  и alpha плавно растёт/пульсирует, при уходе — гаснет.

`trigger_N.csx` — белые силуэты (`trigger_15` 70×112, 1011 opaque px —
контур открытой двери; `trigger_16` 76×117, 3217 opaque px — залитый
силуэт). Это **подсветка при наведении**, не арт open/close. Уточнение к
P1-12 research: Client использует trigger-CSX не для `EF_TRIGGER` (тип
`0x10`), а через host-массив `world+0x3d564` для hover-подсветки двери
(`EF_DOOR`); `EF_TRIGGER` по-прежнему не рисуется Client'ом.

### 3.4 Скрипты/нативы

- `RS_SetDoorState` (`Server.dll` `0x41c74` → `0x14029388` → `0x14024228`):
  пишет `state` в server entity `+0x24`, ставит/снимает `0x100/0x1000` на
  клетках cg-группы `entity+0x368`; напрямую Client-визуал не трогает.
- Клиент реагирует на изменение `[entity+0x24]` в update `0x12039190`
  (§3.1). Точный транспорт синхронизации server→client `+0x24` в этом
  research не трассирован (network protocol Client `0xd4240…` — отдельная
  подсистема); для порта точка входа — `LevelScreen::set_door_state`.
- SEF `script_name` (3/201 дверей) → серверные переменные `bOpenDoor`/
  `bStateDoor` (`Server.dll` строки `0x1408f6f4`/`0x1408f700`, скриптовый
  путь `0x1402...`); у `l6_2_2` `script_name` пуст у всех. `BLK_DOOR`
  `open_trigger`/`close_trigger` — имена TDSC-триггеров `T9..T23`
  (серверный триггерный путь; точная привязка trigger→door не трассирована,
  `unverified`; для `l6_2_2` открытые двери стартуют из SEF `is_opened=1`).
- Отдельного native/скрипта, меняющего визуал двери помимо состояния
  `entity+0x24`, в Client/Server не найдено. `.ssh` (`door_open.ssh`/
  `door_close.ssh`) — звуковые шейдеры, не арт.

## 4. Сравнение с портом

- `LvlDoor` (`src/assets/include/gl/assets/lvl.hpp`, `lvl.cpp:195-217`)
  хранит только `name` + `cell_group` (`fields[0]`, `fields[3]`); строки
  `open_trigger`, `close_trigger`, `alt_group`, `static_name` отбрасываются.
- `LevelDoor` (`src/game/include/gl/game/level.hpp`) — `name`, `state`,
  `cells` (cg-группа); `resolve_level_door` берёт `is_opened`, `is_inversed`
  не учитывает (в корпусе 0).
- `LevelStatic` (`level.hpp`) — только `number`, `x`, `y`, `image`; `name`
  и `flags/param1/param2` не сохраняются; `level_loader.cpp:201-204`
  сортирует статики по `number`; `LevelScreen::statics_` рисует **все**
  статики всегда (`level_screen.cpp:593-597`).
- `DoorRuntime::set`/`LevelScreen::set_door_state` (`door_runtime.cpp:60-69`,
  `level_screen.cpp:206-215`) обновляют walkable и state; `rebuild_door_masks`
  (`door_runtime.cpp:41-54`) ставит `grid.alt` по `door.cells` = **cg-группа**,
  тогда как оригинал использует **alt-группу** (`FUN_1202b4b0` получает
  id из `alt_group`, §3.1). В `l6_2_2` это `cg_to_holl` (10 клеток) вместо
  `alt_to_holl` (133) — P1-12a/D-143 баг; по корпусу alt-клеток 22 429
  против 5 481 cg (102/226 записей alt>cg).
- Итог для бага: `door_to_holl` (`is_opened=1`) должен скрывать
  `L6_2_2_static_1` (`&=~2`) и ставить alt на `alt_to_holl`; порт рисует
  `static_1` всегда и alt ставит на `cg_to_holl`.

## 5. Data counts (0/N)

- `l6_2_2`: 7 doors, 7 statics, 7 cg/alt групп + `default`; `static_1`
  60×118; SEF `is_opened=1`: `door_cand_room`, `door_lamp_room`, `door_to_holl`.
- Корпус 175 LVL: 309 statics (p1=1: 239, p1=3: 70, p2=2: 309); 226
  `BLK_DOOR`; static_name missing 1 (`l9_2_1` `__NOT_DEFINED__`); alt/cg
  group missing 1 (та же запись); 201 SEF дверей (98 open), 0 unresolved;
  open SEF doors: 96 static p1=1, 2 static p1=3.
- Alt-группы: 226/226 записей ссылаются на группу; суммарно 22 429 клеток
  (cg: 5 481).
- `trigger_*.csx` в `l6_2_2`: 32 файла (0..31); T9..T23 — 15 триггеров
  (size 59–134 × 111–159, кроме `trigger_21` 328×241).

## 6. Outcome

**Outcome A — механизм извлечён, реализуемо.** Визуал двери в оригинале:

1. Закрытая дверь = static `<static_name>` (бит 1 `flags` установлен);
   открытая = static скрыт (бит 1 снят), виден открытый проём `layer.jpg`.
   Отдельного open-спрайта нет.
2. Alt-маски переключаются по клеткам **`alt_group`** (5-я строка
   `BLK_DOOR`), closed→`0x40000000`/alt, open→primary.
3. Hover-подсветка (белый силуэт `trigger_<N>.csx`) — отдельная
   `EF_DOOR`-фича, не влияет на open/close арт.

Scope следующей задачи (**P1-12d — door visual open/close**):
- `LvlDoor`/`LevelDoor`/`LevelStatic`: сохранить `alt_group`, `static_name`,
  `flags` (`param1/param2`), имя статика; `LevelDoor` привязать к
  alt-cells (из `BLK_CGRP`) и static index/name; учесть `is_inversed` при
  эффективном состоянии (корпус 0, но правило из `0x12038d94`).
- `LevelLoader`: начальная видимость статиков = `(flags&1)&&(flags&2)`;
  применить состояние дверей (closed → static bit1=1, open → 0) и alt
  маски по alt-cells; сохранить файловый порядок статиков (не сортировать
  по `number`, как оригинал `0x2d53c`).
- `LevelScreen`: рисовать только видимые статики; `set_door_state`
  переключает видимость static по имени и alt-masks по alt-cells;
  `rebuild_door_masks` использовать alt-cells вместо cg-cells.
- Тесты: unit/real `l6_2_2` (`door_to_holl` open → `static_1` скрыт,
  closed → виден; alt-cells = `alt_to_holl` 133, не `cg_to_holl` 10;
  initial state `door_lamp_room`/`door_cand_room`), корпус: все SEF-двери
  резолвят static/alt-group; `glview_screenshot`/`gl_game` зелёные;
  visual gate `l6_2_2` — пользователь.

Residual/не входит в P1-12d:
- Hover-подсветка trigger-силуэтом (`EF_DOOR` pass7 `0x1202e1fc` +
  `0x39244`) — отдельный P4/EF_DOOR/follow-up (нужны trigger-записи и
  CSX-массив host; в порте не реализовано).
- Звук open/close `.ssh` (`0x120c02a0`) — P8 (`.ssh` shaders не арт).
- Точный server→client транспорт `entity+0x24` — unverified; порт
  использует существующий хук `RS_SetDoorState`/`set_door_state`.
- `l9_2_1` LVL-only `door_closet` (`__NOT_DEFINED__`) — SEF-двери нет,
  порт её не создаёт (P6a11 residual).
- `is_inversed`: в корпусе не встречается (0/201); правило из `0x12038d94`
  (`s = s==0`) — на будущее.

## 7. Provenance

- Static: `llvm-objdump -d --x86-asm-syntax=intel --no-show-raw-insn`
  (`Client.dll`: `0x1202b4b0`, `0x1202d53c`, `0x1202e148`, `0x1202e1fc`,
  `0x12038cc4`, `0x12038d38`, `0x12038d94`, `0x12039190`, `0x120391f0`,
  `0x12039244`, `0x120c1ef8`, `0x120c20cc`, `0x120c6130`, `0x120ca88c`;
  `Server.dll`: `0x14024228`; `GoldenLand.exe`: world vtable `0x484a00`
  (`0x427e1c..0x427fe0`), SDSC parser `0x426b07`, trigger-CSX loader
  `0x425fac`, world ctor `0x427890`).
- Data: `glpak extract` `levels.pak` → `%TEMP%\opencode\p1-12c\levels`
  (175 LVL, SEF, scripts); `l6_2_2.lvl`/`l6_2_2.sef`; `glpak decode-csx`
  `static_1.csx`, `trigger_9..23.csx` → `%TEMP%\opencode\p1-12c\png`;
  PIL-crop `layer.jpg` `(1090,1180,1190,1350)`.
- Temp scripts (не коммитятся): `%TEMP%\opencode\pe_read.py`,
  `xrefs.py`, `door_data_scan.py`; output counts в §5.
- Port: `src/assets/src/lvl.cpp:195-217`, `src/assets/include/gl/assets/`
  `lvl.hpp`, `src/game/src/level_loader.cpp:100-133,201-228`,
  `src/game/include/gl/game/level.hpp`, `src/game/src/door_runtime.cpp`,
  `src/app/src/level_screen.cpp:206-215,312-325,593-597`.

## 8. Implementation (P1-12d, 2026-12-15, D-146)

- `LvlDoor` хранит 6 строк (`name/open_trigger/close_trigger/cell_group/
  alt_group/static_name`); `LevelStatic` — `name` + `flags = param1|param2<<16`;
  `LevelDoor` — `alt_cells`, `static_name`, `inverted`, `visual_open()`.
- `resolve_level_door` резолвит alt-группу по `alt_group` (missing → пустые
  `alt_cells`, без skip), `static_name`, `is_inversed`.
- `apply_door_static` выставляет/снимает static `flags` бит 1
  (`open→&=~2`, `closed→|=2`); `rebuild_door_masks` — по `alt_cells` и
  `!visual_open()` (`tile/2`).
- `level_loader.cpp`: статики в файловом порядке (без `stable_sort` по
  `number`), `name/flags` из `BLK_SDSC`, начальное состояние SEF-дверей.
- `LevelScreen`: `Sprite.level_index` в `level_.statics`, рендер только
  `(flags&1)&&(flags&2)`; `set_door_state` переключает static и alt-grid.
- Tests: `test_lvl.cpp` 6 полей; `test_door_runtime.cpp` visual bit/inverted,
  alt cells, resolution; `test_level_loader.cpp` file order/flags/`l6_2_2`
  visual state (`door_to_holl` open → `static_1` скрыт; `alt_to_holl` 133);
  `test_real_doors.cpp` real `l6_2_2`. `gl_game_tests` 573/573 (406 918
  assertions), `gl_assets_real_tests` `*level loader*` 10/10 (20 920
  assertions), `glview_screenshot_tests` 11/11 (3 686 530 assertions), full
  `ctest` 23/23 (1921.57 s). Manual visual gate `l6_2_2` OPEN (user).
