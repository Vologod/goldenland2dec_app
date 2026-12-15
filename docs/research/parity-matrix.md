# Parity matrix

Обновлено: 2026-11-17. Исходно (2026-11-05) — read-only аудит существующего
состояния; Phase 1a добавила evidence VM-паритета и native dispatch (код
порта менялся, см. D-049); Phase 1b1 добавила evidence person-параметров
и Hero stat-блока (D-050); Phase 1b2a добавила inventory-запросы Hero
(D-051); Phase 1b2b1 добавила мутации Hero inventory (D-052); Phase 1b2b2a
(NPC `.inv` loot research, docs-only) переоткрыла RNG-строки под D-053
(D-030 superseded); P4 RNG parity (2026-11-08, D-053/D-054) закрыла
формулы/seed RNG-строк, но оставила документированные ограничения потока;
Phase 1b2b2b (core NPC `.inv` loot, D-055) добавила парсер, генератор
`FUN_1404b1c0` (два прохода) и NPC-main-контейнеры; restock остаётся
blocked; Phase 1b2b3 (inventory transfers, D-056) добавила
`transfer_item`/`transfer_all`, native handlers и real P387 test; Phase
1b2b4a (read-only trade overlay, D-057) добавила pass-1 `entity+0xC` как
NPC trade-список, `TradeOverlay` и `RS_PassToTradePanel` (`0x700000D`);
Phase 1b2b4b (trade transactions, D-058) добавила `TradePrice`,
whole-stack `buy_trade`/`sell_trade`/`exchange_trade`, staging/Exchange UI
и `glgame` hooks; Phase 1b2b2c (specials research, D-059) — `implementable`
scoped: DB/алгоритм/RNG восстановлены, live CW/NPC-mod oracle открыты;
Phase 1b2b2d (specials implementation, D-060) реализовала парсер
`specials.scr`, `SpecialEngine` (R4–R10), интеграцию в production
`glgame` (`mod_count` из ITM effects, `--no-specials` режим); trade-нативы
`0x5000006`/`0x5000007`, restock и save остаются вне scope; live-гейты
specials были OPEN → historical `partial` (NPC-loot oracle закрыт 1b2b2f/D-064; live price CW закрыт 2026-11-12/D-065); Phase 1b2b2f (per-person pre-loot RNG,
D-064) закрыла live NPC-loot oracle на `l1_1` (0/N): weapon + spawn-init
draws в SEF-порядке после loot каждой персоны. P2-15a (save payload
research, 2026-11-12) разобрала контейнер, reader/writer и domains и выдала
verdict `implementable`; write/load остаются `missing` до P2-15b/c.
P2-9 (35 Hz research + implementation, 2026-11-13) доказала оригинальный
host-гейт: `trunc(1000/sv_fps)` = 28 ms at 35, один тик на кадр, без
accumulator/catch-up/clamp; порт реализован (P2-9a/b, D-068): 28 ms gate,
один sim step на тик, headless 16 ms frame schedule. Остаются U1 (host
frame time), pause/gate (port choice) и config plumbing — parity `partial`.

Матрица — единый источник истины о покрытии паритета. Строка без evidence не
считается подтверждённой. Источники: `parity-audit-p0-p1.md`,
`parity-audit-p2-p3.md`, `parity-audit-p4.md` (2026-10-22/23), `STATUS.md`,
`PROJECT.md`, specs/plans P4d/A8/P5a/P5b1 и real-data тесты.

Статусы:

- `verified` — подтверждено оригиналом (RVA/offset/live) или точным
  real-data прогоном, который пинит утверждение.
- `partial` — данные/формат доказаны, семантика из вторичного источника или
  тест не пинит count.
- `unverified` — evidence из оригинала нет.
- `missing` — не реализовано.
- `contradicted` — противоречит подтверждённому факту / воспроизводимый дефект.
- `superseded` — заменено более поздним решением (ссылка обязательна).

ID: `P4a-*`, `P4b-*`, `P4b2-*` — прежние A/B/C из аудита (переименованы,
чтобы не путать с backlog-задачами A1–A8).

## Сводка

Счётчики: заполняются из таблиц ниже (см. `## Итог`).

Топ приоритетных пробелов:

1. **B1 VM** — Phase 1a сверила VM с `Server.dll` (`P3-4` verified;
   `P3-5`/`P3-6`/`P3-7`/`P3-8` partial: недоказанные overflow/string/
   budget случаи остаются `unverified`).
2. **B2 нативы** — реестр и `GameScriptHost` есть; поддержаны 34/65
   (`Exit`/`Signal`/`Console`/`Cmd`/`D_PlaySound` + три person-натива
   Phase 1b1 + три inventory-натива Phase 1b2a
   (`RS_TestPersonHasItem`/`RS_GetItemCountI`/`RS_GetMoney`) + два
   mutation-натива Phase 1b2b1 (`RS_PersonAddItem`/`RS_PersonRemoveItem`)
   + два transfer-натива Phase 1b2b3
   (`RS_PersonTransferItemI`/`RS_PersonTransferAllItemsI`) +
   `RS_PassToTradePanel` (`0x700000D`) Phase 1b2b4a),
   `vm_internal` 3, `unsupported` 46; 28 unsupported натива требуют подсистем
   (lifecycle/party/остаток inventory/quests/time/world) → возвращают 0
   (`P3-9`); 3 `vm_internal` — внутренние ID VM, не подсистемные; id `0`
   встречается 51 раз (`P3-3`). Phase 1b2b4b добавила runtime/overlay
   trade (`TradePrice`, buy/sell/Exchange), не новые нативы;
   `0x5000006`/`0x5000007` остаются unsupported.
3. **B3 save/load** — формат разобран (P2-15a, `implementable`); payload
   читается и грузится в first increment/entities parser (P2-15b/b1a), restore
   persons исследован (P2-15b1b, `scoped`), но не реализован; snapshot write
   done (D-081/D-082); live state c3.
4. **B4 тайминг** — порт 28 ms gate (`trunc(1000/35)`, один тик на
   кадр, без catch-up/clamp), research + implementation `P2-9`/D-068;
   residual U1 (host frame time) и pause/gate port-choice (`P4b-16`).
5. **PAD crops/anchors** — crops отбрасываются, anchor не сверен с
   `Client.dll` (`P4a-6`, `P4a-12`, `P4a-13`).
6. **6-осевой `CanInteract`** — AABB вместо формулы (`P4c` — см. `STATUS`).
7. **331 runtime-клетка** — двери/скрипты не меняют проходимость (`P4b2-5`).
8. **P5+** — бой, магия, мир, торговля, UI-системы не реализованы.

## P0 — ассеты и форматы

| ID | Подсистема | Пункт | Реализация | Evidence | Статус | Пробел/задача | Источник |
|---|---|---|---|---|---|---|---|
| P0-1 | PAK | magic/count/FAT | `pak.cpp:124-217` | `GoldenLand.exe` RVA `0xd6ac` (`cmp edx,'PAK '` `0xd6f0`; second dword `0` `0xd71a`; count `0xd728`; FAT loop `0xd84c`: name_len/name/size/offset); 16/16 `.pak`, 34241/34241 entries, extract counts = FAT; SHA-256 всех 16 `.pak`; `test_pak.cpp:124-263` | verified | — | audit 2026-12-13 |
| P0-2 | PAK | payload `mode==0` raw, иначе zlib | `pak.cpp:230-278` | `GoldenLand.exe` RVA `0xdb2c`: `mode` `0xdbd3`, `test edx,edx/jne` `0xdbe7`; raw `0xdbef`, `stored`+inflate `0xdc1f`; data mode0=3850/mode1=30391/other=0; 33662 файлов распакованы без ошибок | verified | — | audit 2026-12-13 |
| P0-3 | PAK | запрет дубликатов/лимиты | `pak.cpp:53-108,134,140-151,188,196,204`; `kMaxEntrySize=512 MiB` | оригинал не валидирует (duplicate→map assign `0x40358c`, для равного приоритета первый; overlaps/name_len/count/size без проверок, name в stack-буфере кадра `0xA8`); корпус: 0 дублей/перекрытий, max name_len 87, max size 30 790 036 → строгость порта не срабатывает | partial | на malformed-архивах порт возвращает `format`, оригинал молча перезаписывает/читает; лимиты — решение порта | audit 2026-12-13 |
| P0-4 | VFS | loose → update.N → base | `vfs.cpp:20-35,97-144,151-175` | `GoldenLand.exe` RVA `0xe404` сканирует `<dir>\*.pak`, вызов с `"Data"` `0x42cbf2`; base=0, `*.update.N.pak`→`N` `0xd743-0xd7d9`; замена при `new>existing` `0xd9f4`; loose-first `0x40da80` (`FindFirstFileA`→`2` до pak-lookup); data 579/579 overrides, merged=33662; `test_vfs.cpp:74-201` | verified | loose-roots (`game_dir/Data`, `*.pak` вне `Data`) — расширения порта; ядро подтверждено | audit 2026-12-13 |
| P0-5 | VFS | casefold/`\`→`/` | `cp1251.cpp:145-180`; D-011 | оригинал: lookup-ключ lowercased ASCII (`strlwr` `0x437925` перед map-lookup `0x40dae2`), сравнение побайтовое; data 34241/34241 имён lowercase ASCII с `\`, 0 не-ASCII/uppercase; `test_cp1251.cpp:31-54`, `test_pak.cpp:179-184` | partial | ASCII-casefold подтверждён; Unicode/cp1251-casefold + `\`→`/` — расширения порта (на корпусе 0 расхождений) | audit 2026-12-13 |
| P0-6 | cp1251 | cp1251 → UTF-8 | `cp1251.cpp:6-82` | таблица 128/128 == Windows CP1251 (diffs=0), `0x98→U+0098`; `test_cp1251.cpp:15-70`; реальные cp1251-строки (P3-18) | verified | — | audit 2026-12-13 |
| P0-7 | CSX | заголовок/палитра/transparent | `csx.cpp:36-42` | `Client.dll` `.csx` @VA `0x12123be4`; loader VA `0x120061f4`; transparent VA `0x12006cb4`; corpus 0/19704 по заголовку+палитре; правило прозрачности — ascending first full-u32 match `==transparent_color`, 0 on miss; pre-fix расхождение 257/19704 (rgba 203) теперь структурно 0; `test_csx.cpp` (no-match→0, dup→first) + `test_csx_real.cpp` (19704/252/5; 4 примера→0) | verified | — (residual: ctor zero-init `[this+0xc2]` оригинала не подтверждён; порт явно 0) | audit p0-p1 (task2); D-139 |
| P0-8 | CSX | RLE `0x69..0x6C` | `csx.cpp:44-79` | RLE VA `0x1200587c`; body VA `0x12006960`; независимый байт-парсер: 0 расхождений RLE на 19447 не-спорных | verified | — | audit p0-p1 (task2) |
| P0-9 | CSX | лимиты 64 Ми px | `csx.cpp:7-29`; D-015 | оригинал без проверок (`imul`/`alloc`); порт 64Mi/1e6/≤256; corpus max cc=256, max 1400×41700=58 380 000 | partial | лимиты — политика порта, не оригинал; на корпусе не срабатывают | audit p0-p1 (task2) |
| P0-10 | SDB | подпись/XOR `0xAA` | `sdb.cpp:7-26` | corpus 315/315 OK; 290 подпись / 25 без → XOR; 39 906 записей; 0 дублей id; unsigned `tech_names/descriptions` → читаемый cp1251 | verified (corpus) | — | audit p0-p1 (task2) |
| P0-11 | ITM | условные блоки по типу | `itm.cpp:17-89`; D-012/D-014 | loader `GoldenLand.exe` VA `0x41e450`, строка @VA `0x483820`; corpus 1848/1848 tail=0, fail=0; типы 0–28 все; effects 583, shell 173 | verified (corpus) | статич. таблица типов не декодирована до конца | audit p0-p1 (task2) |
| P0-12 | ITM | неизвестный тип/хвост | `itm.cpp:26-87`; D-012 | corpus 0/1848 unknown, 0/1848 tail; loader найден (`0x41e450`), но fallthrough>28/политика хвоста не трассированы | partial | на реальных данных не задействовано; оригинал не подтверждён | audit p0-p1 (task2) |
| P0-13 | images | BMP/PNG/JPG → RGBA | `image.cpp:13-48` | corpus `items.pak` 1938 BMP (всего 2960) декодируются 0/отказов, 605 размеров; форматы `BI_RGB` 8bpp 2902 / 24bpp 57, RLE нет | verified (corpus) | stb vs GDI подтверждён только для `BI_RGB` 8/24 bpp | audit p0-p1 (task2) |
| P0-14 | LVL | 12 блоков, точный payload | `lvl.cpp:10-43,221-332` | `GoldenLand.exe` loader VA `0x426807…0x4272cf`: block reader `0x401000` ищет блок по 8-байтному имени и пропускает прочие (seek по size `0x401063`); 10 `BLK_*` @ file `0x51c20…` (VA `0x484c20…0x484cb4`); LVER==`0x10003` (3.1) `0x426b47`/`0x426ddc`/`0x427206`, иначе `_NOT_DEFINED_` `0x484c68`; DOOR = 6 строк/запись `0x427318…`; corpus 175/175 parse, все version 3.1 (175), 226 doors, 25 empty SENV; `BLK_WTHR`/`BLK_LFLS` отсутствуют во всех 3 бинарниках (byte-search) → оригинал их не читает; `test_real_levels.cpp:60-98` | verified (corpus 3.1) | порт требует ровно 12 блоков в фикс. порядке и валидирует WTHR(size4)/LFLS(u32), оригинал ищет 10 по имени и пропускает WTHR/LFLS → расхождение только на отсутствующих/переставленных блоках (0/175 retail); ветка version!=3.1 не моделируется (unit 3.7 — не oracle) | audit p0-p1 (task3) |
| P0-15 | LVL | тайлы/чанки/проходимость | `walk_grid.cpp:10-39` | live `world+0x330`, `FUN_00426234`, vtable `0x484a00`; `l1_1` 230×224=51520, 18028 blocked, 0/51520 mismatch (`p4b2-walkability-pathfinding.md:73-96`; `parity-audit-p4.md` C1-C4); `test_walk_grid.cpp:106-118` | verified | — (чанки хранятся в файловом порядке; column-major — портовая деталь `build_walk_grid`, подтверждена live 0/51520) | audit p0-p1 (task3) |
| P0-16 | LAO | пары `(height,delay)` | `lao.cpp:11-31`; `animation.cpp:5-10` | `Client.dll` loader VA `0x1202ae76`: два u32 `ReadFile` → height, delay; anim path `0x12124bfc`/`0x12124c20`; ctor `0x120215b4`: `frame_count=image_height/height` (`idiv` `0x120215f7`), `delay<=0→1` (`0x12021721`/`0x1202182a`); corpus 33/33, 84 entries, height 22..1488, delay 50..100, 0 zero/neg (`test_real_levels.cpp:100-138`); **Fixed 2026-12-13, closed 2026-12-14 (D-141):** `animation_frame_index` treats `delay_ms==0` as 1 ms (`test_animation.cpp` `(0,0,4)=0,(1,0,4)=1,(4,0,4)=0,(501,0,4)=1`) | verified | residual: единица `delay` (ms) выводится из `animation_frame_index`, прямо не названа; `delay<=0` retail 0/84 → данных не меняет | audit p0-p1 (task3); D-141 |
| P0-17 | SEF | pack/persons/cell_groups | `sef.cpp` | `Server.dll` loader VA `0x14031409…0x140315a4`: секции `pack:`/`persons:`/`points_entrance:`/`cell_groups:`/`triggers:`/`doors:` (`0x1408fefc…0x1408ff18`), неизвестная секция → следующий токен (`0x14031549→0x140315a4`); Person keys `direction/radius/route/route_type/tribe/scr_dialog/scr_inv` (`0x82b94…0x82be4`); corpus 261/261, l1_1 16 persons/9 groups/15 scripts (`test_real_persons.cpp:46-232`, `test_real_levels.cpp:140-154`) | verified (corpus+keys) | точный лексер/грамматика (кавычки/комментарии/вложенные `{}`) — портовая реализация, побайтовой сверки токенайзера нет | audit p0-p1 (task3) |
| P0-18 | PAD | заголовок/маски/crops/shadow | `pad.cpp:196-279` | corpus sweep: 276/276 parse, **2450** анимаций, 0 fail, 191495 crops, 315640 shadow crops, 0 zero/neg delay; формат (header 12B `PAD `/dataSize/masks, per-anim fields, crops/shadow tables, trailer) — editor `PAD_Parser.cpp`/`formats.md:169-217`; спец-файл `l0.p1081_interwizards07` с trailer-анимациями; `test_real_persons.cpp:46-87` | partial | тест пинит только `animations > 0` (2450 в stdout, не assert); формат из редактора, не из `Client.dll`; crops/shadow рендером не потребляются (P4a-6) | audit p0-p1 (task3) |
| P0-19 | CSX frames | вертикальные кадры по LAO | `csx_frames.cpp:24-42` | `Client.dll` ctor `0x120215b4`: `frame_count=floor(image_height/height)` (`idiv` `0x120215f7`), `>0x80`→error, кадры y=0,height,2height…; corpus 84 `anim_*.csx` (84 total / 83 in-range by LAO index / 82 referenced by non-empty ADSC), 28 уровней с BLK_ADSC, 85 описаний, 82/82 используемых csx нарезаются по LAO height без ошибок; все image_height % height == 0 (0 коротких кадров); **Fixed 2026-12-13, closed 2026-12-14 (D-141):** floor-нарезка, остаток отброшен, короткого последнего кадра нет (`test_csx_frames.cpp`: 2×6/4→1 кадр, 2×5/2→2 кадра); `l89_1_a` `anim_4` 41700/834=50 без изменений | verified | residual: `frame_height > image.height` — порт-защита (оригинал клампит); retail 0/83 неделимых → данных не меняет; ADSC↔anim/lao mismatch `l3_2/l4_1/l4_2` — P1-3 (closed D-140) | audit p0-p1 (task3); D-141 |
| P0-20 | CS/save | CS/person_script/save парсеры | `cs.cpp`, `person_script.cpp`, `save.cpp` | cross-reference: evidence относится к P3a/P4a (`parity-matrix` P3-1…P3-3 CS 555/555, P4a-8 person scr 15/15, P2-12/P2-15 save) | partial (cross-ref) | не аудируется в P0; см. P3a/P4a/P2-15 | audit p0-p1 (task3) |

## P1 — уровень и рендер

| ID | Подсистема | Пункт | Реализация | Evidence | Статус | Пробел/задача | Источник |
|---|---|---|---|---|---|---|---|
| P1-1 | загрузчик | SEF → pack → LVL → `layer.jpg` | `level_loader.cpp:34-56,75-142` | `GoldenLand.exe` `levels\lvl\%s.lvl` @file `0x51b94`; `Client.dll` `levels\pack\%s\bitmaps\layer.jpg` `0x12124c84` @ `0x1202b3d5`, фолбэк `layer.bmp` `0x12124ca8` @ `0x1202b419`; pack из SEF; 175 pack с `layer.jpg` | verified (chain; layer.bmp fallback missing) | порт не пробует `layer.bmp` (retail 175/175 jpg → 0); фон≠`MPSZ` — только warning | audit p0-p1 (task4) |
| P1-2 | статика | `static_<number>.csx`, anchor left-top, порядок | `level_loader.cpp:176-203`; `level_screen.cpp:313-344,577-590` | `Client.dll` statics render `0x1202d53c`: `number=[desc+0x114]`, битмап `statics[number]` (stride 200) `0x1202d638`, `x=[desc+0x10c]`,`y=[desc+0x110]` без вычитания размеров → top-left; loader `%d`=index, `static_<i>`; дубли → тот же файл в нескольких точках; **P1-12c research (D-145):** draw iff `(flags&1)&&(flags&2)` (флаги `param1\|param2<<16`; дверь open/close переключает бит 1), порядок = файловый (не `number`) | verified | mapping/anchor совпадают; **P1-12d (D-146):** `flags` (`param1\|param2<<16`) сохранены, рисуются только `(flags&1)&&(flags&2)`, порядок файловый (не `number`); real `l6_2_2` open/closed + `glview_screenshot` 11/11; гэпы/битые файлы — error-policy (P1-9) | audit p0-p1 (task4); doors-visual-open-close.md; D-145/D-146 |
| P1-3 | анимации | ADSC ↔ `anim_<number>` ↔ `lao[number]` | `level_loader.cpp:207-270` (animation block) | `Client.dll` anim render `0x1202d984`: `imul [desc+0x114],0x858; +[0x11c]` → `anims[number]` (`0x1202da47`); loader грузит `anim_<i>`+`lao[i]`, i=0..max(number) (`N=max+1`), `anim_%d` `0x12124c20`; эффективно `anim_<number>`+`lao[<number>]`, одна копия на ADSC-описание (дубли numbers → один файл в разных точках). **Fixed 2026-12-13 (D-140):** порт грузит `anim_<number>.csx`+`lao[number]` по `description.number` (cache per number, file order), дубли в каждой позиции, out-of-range `number` → `lao.back()` (stale, inferred). Данные: `l1_1`[0,1]; `l3_2`[1,0,0], `l4_1`[0,0], `l4_2`[0,0], `l89_1_a`[1,2,4,0]; `test_level_loader.cpp:38` (l1_1), `:134` (l3_2), `:158` (l4_1), `:178` (l4_2), `:195` (l89_1_a) | verified | residual: out-of-range `lao.back()` stale поведение inferred (retail только `l89_1_a`); P0-19 ceil/floor отдельно | audit p0-p1 (task4); D-140 |
| P1-4 | анимации | тайминг `(elapsed/delay)%frames`, `delay<=0→1` | `animation.cpp:5-10`; `level_loader.cpp:270` | `Client.dll` `0x12021b60`: `frame=((GetTickCount()-start)/delay)%frame_count` (integer `div`/`idiv`); таймер `[0x120f51b0]`=delay-import `GetTickCount` (@file `0xf6632`) → unit `delay`=**ms**; `start`=`[+0x838]` из `0x12021554`/`0x12021cf0` при загрузке; loop через `0x12021d10(arg=0)`; ctor `0x1202161d`/`0x12021721` `delay<=0→1` (P0-16); **Fixed 2026-12-13 (D-141):** `delay==0→1` (`test_animation.cpp`) | partial | формула+ms+`delay==0→1` совпадают (D-141); residual: origin `elapsed` — порт `simulation_clock_ms_` от старта приложения (не сбрасывается на load) vs load-time `start` (постоянный сдвиг фазы; цикл тот же, на данных 0/84) | audit p0-p1 (task4); D-141 |
| P1-5 | порядок | фон → статика → анимации | `level_screen.cpp:574-590` | заменено A7 (D-036): Y-sort статика/LAO/персоны (`FUN_120c8e68`, comparator `0x1202bbdc`) + A8 (D-037) маски; passes `0x1202d53c`/`0x1202d984` | superseded | baseline порт: статика→анимации→Y-sort только персон; единый Y-sort — D-036 | audit p0-p1 (task4); A7/A8 |
| P1-6 | тайлы | 12×9, чанк 24×18 | `level_screen.cpp:34-35,837-876,1087-1099`; `camera.cpp:9-10` | `Server.dll` `FUN_140222d0` RVA `0x222d0` (`x*12+6`, `y*9+4`) → тайл 12×9; `BLK_MHDR` 4 тайла×6B → чанк 24×18; live mask-grid 115×112 @ 24×18 (`a8-mask-parity.md:76-82`, `FUN_1202BF60` `px/24`,`py/18`) | verified | статика/фон — пиксельные (P1-1/P1-2), сетка к ним неприменима (N/A), не пробел | audit p0-p1 (task5) |
| P1-7 | камера | clamp/pan/zoom | `camera.cpp:30-83`; `glview/main.cpp:402-488,535-539` | viewer: clamp `[0,world−view]`, pan `600/zoom`, zoom `0.25…4.0` к курсору; оригинал — игровая камера за героем (PROJECT P10), не извлечена | unverified vs original | viewer ≠ follow-camera; точное различие — backlog P10; parity не заявлена | audit p0-p1 (task5) |
| P1-8 | текстуры | nearest, RGBA32, blend | `sdl_context.cpp:24`; `texture.cpp:57-72`; `csx.cpp:85-99` | `Client.dll` импортирует `DDRAW` (`DirectDrawCreateEx`) + `GDI32` (TextOutA/SetPixel/CreateFontA/…), D3D нет; порт nearest (`SCALE_QUALITY "0"`) + RGBA32 + BLEND; CSX alpha 0/255 | partial | DirectDraw Blt-флаги (nearest/colorkey) и GDI-текст не изолированы; 0/255 → BLEND≡colorkey; backlog | audit p0-p1 (task5) |
| P1-9 | ошибки | fatal vs warning+skip | `level_loader.cpp:75-142,144-174,176-268,271-274` | fatal: SEF/LVL/background read+parse, пустой pack, persons; warn+skip: door/mask/static/LAO/anim, ADSC↔LAO count, MPSZ≠bg; load-sweep: 40 mask-missing (all sentinel `mask_4294967295`), 3 anim-count (`l3_2/l4_1/l4_2`), 1 person-no-route | partial | нет fault-injection: missing LAO, bad static CSX, MPSZ≠bg, door-miss; ADSC/LAO mismatch не запинен; поведение оригинала не конвертировано | audit p0-p1 (task5) |
| P1-10 | real-data | загрузка всех уровней | временный harness (`GameVfs`+`load_level`) + `test_real_levels.cpp:60-98` | SEF 261/261 parse, **247/247** single-entry load ok, 152 packs; pack-sweep (asset-level, bypass `load_level`/walk-grid) **175/175** LVL+bg+static+anim, **0 fatal**; 23 LVL без SEF; `test_real_levels` 175/175 | verified | 0/247 SEF, 0/175 pack fatal; 23 LVL недостижимы (нет SEF); 3 anim-count = P1-3 | audit p0-p1 (task5) |
| P1-11 | скриншот | детерминизм/harness | `glview/main.cpp:335-400`; `test_glview_screenshot.cpp` | `glview_screenshot_tests` 11/11, 3 686 530 assertions; пинятся 1280×720, цвета ≥2, relative diff-пороги (`>1000/10000/100/0`), один точный `frames=625 ticks=312 simulation_ms=9984` | partial | нет SHA-256/golden-counts; diff-пороги могут маскировать регрессию | audit p0-p1 (task5) |
| P1-12 | маски | загрузка mask/trigger CSX | `level_loader.cpp:110-174`; `mask_selection.cpp`; `trigger_runtime.cpp` | `mask_<number>.csx` грузится + A8/D-037 foreground (40 missing warn+skip, all sentinel `mask_4294967295`); `alt/mask_*` (157) не грузились до P1-12a; `trigger_*.csx` (2018) не грузятся; `BLK_TDSC`→`level.triggers` только enable-флаги; host `GoldenLand.exe` `…\triggers\trigger_%d` RVA `0x84a80`. **Research P1-12 (2026-12-14, Outcome A verified):** alt-маски используются в штатном игровом рендере через runtime-бит subcell `0x40000000` (close→alt `[+0x114]`, open→primary `[+0x110]`, `FUN_1202f17c`); alt-CSX грузится при `BLK_MDSC flags&1` (stride `0xC8`); данные 175/175 LVL, 5036 masks, 110 `flags&1`, 34 sentinel, 157 alt-файлов, 110/110 flagged имеют alt; `trigger_*.csx` — host-only (`GoldenLand.exe 0x425fac`), Client пути/читателя нет → P4/editor residual; **P1-12c research (D-145):** alt-бит переключается `FUN_1202b4b0` по группе **`alt_*`** (5-я строка `BLK_DOOR`), порт использует `cg_*` → исправлено P1-12d (D-146) | verified | masks superseded A8/D-037; alt-masks implemented (alt=closed/primary=open): `lvl.cpp` (`LvlMask.flags`), `level_loader.cpp` (`LevelMask.flags/alt_image`, alt load on `flags&1`), `door_runtime.cpp` (`rebuild_door_masks`, tile→chunk `/2`, closed→alt), `mask_selection.cpp` (`CellMaskSelection.alt`), `level_screen.cpp` (alt foreground + draw); tests `gl_assets` 295/295, `gl_game` 571/571, real `l6_2_2` flagged=7 alt + closed-door cells, `glview_screenshot` 11/11; trigger-спрайты host-only → **P4 EF_TRIGGER** residual, не P1. **P1-12b (2026-12-14, D-144):** duplicate mask `number` — `l6_2_2` data inspection находит повторы 72×2, 68×2, 5×5, 29×2 (тест пинит только number 72 ×2; counts/индексы не pinned) с разными `(x,y)`; overlay выбирается по исходному `index` (`LevelMask.index`/`MaskOverlay.index`), не по `number`; тест пинит `level.masks[i].index == i`, два различных source index у number 72 и `level.masks[id].index == id` для subcell id; уровни с уникальными номерами без изменений; **P1-12d** (fix alt-group + door static visibility, D-145) | audit p0-p1 (task5); A8/D-037; p1-12-alt-masks-triggers.md; doors-visual-open-close.md; D-142/D-143/D-144/D-145 |
| P1-12c | двери | open/close визуал двери | research (`docs/research/doors-visual-open-close.md`) | `Client.dll` EF_DOOR ctor `0x12039410`/init `0x12038d94`/update `0x12039190`/apply `0x12038d38`: closed = static (`flags` bit1 `|=2`), open = `&=~2` → `layer.jpg` open doorway; alt toggle by `alt_*` group (`FUN_1202b4b0`, 5th BLK_DOOR string), not `cg_*`; hover = white `trigger_<N>.csx` silhouette (`0x1202e1fc` + `0x12039244`) residual; corpus 175 LVL/309 statics/226 doors/201 SEF doors (98 open) | verified | Outcome A (research complete 2026-12-15, D-145); fix implemented **P1-12d (D-146)**; visual gate user `l6_2_2` PASSED 2026-12-15 | doors-visual-open-close.md; D-145/D-146 |
| P1-12d | двери | open/close фикс визуала | `LvlDoor` 6 строк; `LevelStatic.name/flags`; `LevelDoor.alt_cells/static_name/inverted/visual_open`; `apply_door_static`; `rebuild_door_masks` alt-cells; `level_loader.cpp` file order + SEF state; `level_screen.cpp` visibility + `set_door_state` | `0x1202d53c` `(flags&1)&&(flags&2)` + file order; `0x12038d38` `&~2`/`|=2` + `alt_*` cells; `0x12038d94` `state^inversed`; real `l6_2_2` open doors hide statics, `alt_to_holl`=133; corpus 201 SEF doors | verified | automated green: `gl_game_tests` 573/573, `gl_assets_real_tests` `*level loader*` 10/10, `glview_screenshot_tests` 11/11, full `ctest` 23/23 (1921.57 s); **manual visual gate PASSED (user, 2026-12-15)**; residual hover trigger sprite (P4/EF_DOOR), `.ssh` sound (P8), server→client sync unverified | test_door_runtime/test_level_loader/test_real_doors; D-145/D-146 |
| P1-12e | маски | cell-mask selection/отрисовка | `select_cell_mask(..., person_cell_x)` right-scan `x >= person_cell_x`; `select_column_masks`; `draw_rect_masks(person_x, person_y, ...)` per-column/subcell id match (`0x839c[sub*0x3c+col*4]`) | `0x1202bc54` (condition `renderer+0x9588 <= x`), `0x1202f17c` (`param_4=1` strict `id == selected[col][sub]`); real `l6_2_2` row52 col80/82; unit right-boundary/per-column | verified | automated green: focused 9/9, `glview_screenshot_tests` 11/11, full `ctest` 23/23 (2644.22 s); **manual visual gate PASSED (user, 2026-12-15)** | test_mask_selection/test_real_doors/test_hero_wear_real; a8-mask-parity; D-147 |

## P2 — ядро, конфиг, консоль, tick, save

| ID | Подсистема | Пункт | Реализация | Evidence | Статус | Пробел/задача | Источник |
|---|---|---|---|---|---|---|---|
| P2-1 | INI | line model/comment/bind | `config.cpp:21-70,212-248` | real INI round-trip | partial | семантика оригинального парсера | audit p2-p3 |
| P2-2 | INI | typed get/set | `config.cpp:137-206` | unit | partial | case/missing/newline — решения порта | audit p2-p3 |
| P2-3 | INI | используемые ключи | `main.cpp:907-949`; `server.cpp:120-207` | real INI | partial | набор/приоритет ключей не извлечён | audit p2-p3 |
| P2-4 | INI | save temp+rename | `config.cpp:102-135`; D-019/D-020 | unit + real | partial | атомарность/ошибки — решение порта | audit p2-p3 |
| P2-5 | консоль | registry/execute/help | `command.cpp:57-127` | unit | unverified | парсер консоли оригинала | audit p2-p3 |
| P2-6 | консоль | buffer/history/keys | `console.cpp:15-53` | unit | unverified | лимиты 256/64/10 — порт | audit p2-p3 |
| P2-7 | команды | 9 команд из ~137 | `main.cpp:802-893` | string scan `Client.dll` | partial | `game_load` отсутствует; snapshot `game_save` done (D-082) | audit p2-p3 |
| P2-8 | состояния | boot/menu/level | `state.cpp:6-27` | только порт | unverified | boot/logo/loading/save-menu | audit p2-p3 |
| P2-9 | tick | 28 ms gate, one tick per host frame (port) | `server.hpp:8-13`; `server.cpp:68-97`; `level_simulation.cpp:149-250`; D-021/D-068 | research `p2-9-35hz.md`: host gate `trunc(1000/sv_fps)` = 28 ms at 35, one tick per host frame, no accumulator/catch-up/clamp; D-033 consistent. **P2-9a/b (D-068):** integer-ms clock, 28 ms gate, one tick/`tick(dt)`, one sim step (`speed*delta_ms/1000`), STAY_ROTATE `((go_delay-17)/3)*2`, headless 16 ms schedule; full `ctest` 19/19 (1296.70 s) | partial | gate implemented and verified against asm; residual U1 host frame time/effective period, pause/gate port-choice (OQ-T4-3), config plumbing absent, movement `0.8` vs U-C1, `sv_fps != 35` | audit p2-p3; A5; P2-9 research/impl; D-068 |
| P2-10 | pause | команды до pause | `server.cpp:68-148` | port tests | partial | порядок/семантика не извлечены | audit p2-p3 |
| P2-11 | граница | ServerCore/ClientCore | `server.cpp:105-218` | design | partial | нет сериализации мира/событий | audit p2-p3 |
| P2-12 | save header | 112 байт/версия/title | `save.cpp:12-50` | 28 слотов | verified | unknown 28/38/104/108 | audit p2-p3 |
| P2-13 | save scan | `slot<N>.sav` | `save_manager.cpp:34-123` | 28 файлов | partial | лимит слотов/чужие файлы | audit p2-p3 |
| P2-14 | save UI | список/скролл/сообщение | `main.cpp:1300-1406` | screenshot tests | partial | оригинальный `save_load_menu.scr` | audit p2-p3 |
| P2-15 | save payload | чтение/запись мира | first increment: decode + load; entities parser | research `p2-15a-save-payload.md`: 7 блоков 28/28; reader `FUN_1403210c` `0x3210c`, writer `FUN_14031b64` `0x31b64`; `BT_SCRN ` = client preview; OQ-1…OQ-13. **P2-15b (D-066):** `SavePayload` decode 28/28, `--dump-save`, `--load-save`/Continue грузят уровень (SEF) + P5a hero, atomic rollback. **P2-15b1 (research, D-069):** `BT_ENTS` type map `{2,8,16,32}`, terminator 1; readers/body sizes proven; parse 2599/2599 sections 0 mismatches; `BT_PNAME` count == type-2 2599/2599; `BT_RGINF` 36 B; verdict `scoped`. **P2-15b1a (D-070):** production parser `SaveTailEntry.rginf`/`person_names`/`entities` (type `{2,8,16,32}`, terminator 1, type 4 rejected); corpus 2599/2599 exact, histogram `{2:14507,8:354,16:12090,32:2591}`, PNAME==type2 2599/2599, RGINF latch 1920/679; `--dump-save` `entities/pnames/rginf_latch`; full `ctest` 19/19 (1206.72 s). OQ-12 note: entity **type map resolved**, named per-person fields still open. **P2-15b1b (research, D-071):** type-2 field map (verified/inferred/unverified с RVA), item/container layout identical to `BT_HERO` (marker 115405/115405), save reader does not create SEF persons (load-game spawn chain 38277/38435 unverified; SEF-only removal/type-2-only synthesis gated), duplicate policy, chance-gated c0/c1 override/c2 preserved; verdict `scoped` → `P2-15b1b1` position/direction/params, `P2-15b1b2` inventory/containers (entity-container decoder + O4 gate), `P2-15b1b3` `+0x26c0` loot gate/ordering; split person/container tuple oracle O1–O8 over scopes all 14,507 / selected 499 / pinned 19; decoder 499/499 selected (14,507 all) vs port restore 496/496 matched + 3 type-2-only gated; matched created in `BT_ENTS` record order, SEF-only appended after matched unless gate passes; O2/O3/O5/O7/O8 after b1b1: pinned 19/19; corpus counts 496 matched, 43 SEF-only, 3 type-2-only gated; full-line 496 pending (oracle not committed); O4 done (D-073): pinned 19/19, 115,405/115,405 defs, legacy combined text 3/3; containers restored c0/c1 (last-wins duplicates, occurrence keys deferred); O6 done (D-074): due {20,23}, latch-1 11/28, force-gated c0/c1 in BT_ENTS order. P2-15b1b1 restore implemented; `+0x26c0` runtime container override/RNG/live oracle deferred | partial | read/load first increment + entities parser + person-field restore done; write отсутствует; containers restored (D-073); rginf gate (D-074); RNG parity/restock/trigger/live oracle - residual; entity item-record/живой inventory oracle — `unverified`; type 4 never serialized; BT_DIARY/BT_HSTRY framing done (D-078): 1,013 entries/4,855 blocks/sparse 0; HSTRY 40 slots; field/ring semantics unverified; BT_VARS done (D-075): 26,191 values 0/N applied to dialog VM; OQ-5 policy documented; BT_TRIBE matrix done (D-076): 234×234 stored/lookup, 28/28 0 mismatches; OQ-7 labels unverified; save container writer done (D-079): 28/28 decode-equality, deterministic; file write/game_save = c4; typed VARS/TRIBE encoders done (D-080): 28/28 body byte-equality; snapshot save write done (D-081): explicit path, header patch, no Saves/ overwrite; HERO/tail raw; save slots/game_save done (D-082): --save-dir/slot write/console, snapshot | audit p2-p3; p2-15a; p2-15b1; p2-15b1b; p2-15b1b1; D-066; D-069; D-070; D-071; D-072; D-073; D-074; D-075; D-076; D-077; D-078; D-079; D-080; D-081; D-082 |
| P2-16 | provenance | RVA/live для P2 | — | research без RVA | unverified | нужен reverse `GoldenLand.exe` | audit p2-p3 |

## P3 — CS/VM/диалоги/шрифты

| ID | Подсистема | Пункт | Реализация | Evidence | Статус | Пробел/задача | Источник |
|---|---|---|---|---|---|---|---|
| P3-1 | CS | node layout | `cs.cpp:43-126` | 555/555, 338977 nodes | partial | layout из редактора | audit p2-p3 |
| P3-2 | CS | legacy XOR body | `cs.cpp:106-122`; D-022 | 6 файлов, 3 пары | partial | fallback по первому опкоду | audit p2-p3 |
| P3-3 | CS | opcode/function tables | `cs.cpp:128-246` | редактор; id 0 ×51 | partial | id 0 = `unknown` | audit p2-p3 |
| P3-4 | VM | top-level/логика/jmp | `script_vm.cpp:203-650` | research §3–§4: цикл `FUN_1403d944` (`0x3d944`), short-circuit `0x3a7cb`/`0x3a71e`, `jmp` `0x3a141`, `c=d=0` `FUN_1403fb04` `0x3fb15`/`0x3fb18`; D-049 + unit | verified | индекс ответа диалога — P3-8 | Phase 1a Task 2/5 |
| P3-5 | VM | арифметика/битовые/unary | `script_vm.cpp:458-584` | research §4: `/`/`%` `0x3a2a1`/`0x3a222`, `1e10` `0x3a2d8`/`0x3a28f`, `shl`/`sar` `0x3a432`/`0x3a3c2`, unary `0x3a1e2`/`0x3a1ae`; D-049 + unit | partial | int overflow `0x0e-0x10` и DWORD `0x03-0x05` — `unverified` | Phase 1a Task 2/5 |
| P3-6 | VM | assign coercion | `script_vm.cpp:254-287` | research §4: `0x32` `0x3a036`, string dest `0x3a09f-0x3a0b7`; numeric match, D-025 | partial | string-приёмник `unverified` (string-переменных в данных нет) | Phase 1a Task 2/5 |
| P3-7 | VM | limits/errors | `script_vm.hpp:38-40` | research §4: деление/модуль на 0 → `1e10` без ошибки (`0x3a2d8`/`0x3a28f`); sticky errors D-025 | partial | eval budget 100k/limits — решение порта, не извлечено | Phase 1a Task 2/5 |
| P3-8 | VM | dialog data/answer index | `script_vm.cpp:163-201` | research §5: `D_Say` `0x3fc10`, `D_Answer` `0x3fc9c`, `D_CloseDialog` `0x3fc60`; real `2684/2686/2696` | partial | 0-based answer index — порт D-024, `Server.dll` не пинит | Phase 1a Task 2 |
| P3-9 | нативы | dispatch/host | `native_registry.cpp`, `game_script_host.cpp`, `person_runtime.cpp`, `hero_stats.cpp`, `inventory_runtime.cpp`, `item_name_index.cpp`, `npc_loot.cpp`, `inv_table.cpp` | `NativeRegistry` 65/65; supported 34/65 + RS_SetUndeadState 0x700000F (`Exit`/`Signal`/`Console`/`Cmd`/`D_PlaySound`, `RS_GetPersonParameterI`/`RS_SetPersonParameterI`/`RS_GetPersonSkillI`, `RS_TestPersonHasItem` (`0x5000000`)/`RS_GetItemCountI` (`0x5000002`)/`RS_GetMoney` (`0x5000008`), `RS_PersonAddItem` (`0x5000004`)/`RS_PersonRemoveItem` (`0x5000005`), `RS_PersonTransferItemI` (`0x5000001`)/`RS_PersonTransferAllItemsI` (`0x5000003`), `RS_PassToTradePanel` (`0x700000D`)), vm_internal 3, unsupported 28; три person-ID backed `PersonRuntime` + `parse_hero_stats`; три inventory-ID backed `InventoryRuntime` + `ItemNameIndex` (Hero: `BT_HERO` container `0x10`, деньги = type 18); два mutation-ID мутируют mutable `InventoryRuntime` (add/remove: stacking/`max_stack` из ITM, type/flags/style из ITM, деньги — обычная запись `MON_1_0_1`); два transfer-ID мутируют main-контейнеры Hero/NPC (`transfer_item`/`transfer_all`, merge по item id, ITM-поля новых dest-записей); `GameScriptHost` one-shot log; NPC main-контейнеры из `.inv` (pass 2) генерируются при загрузке уровня в SEF-порядке на общем `MsvcRandom` | partial | 28 unsupported ID требуют подсистем (lifecycle/party/остаток inventory/quests/time/world); 3 vm_internal — внутренние ID VM; inventory — Hero + NPC main: `RS_TestPersonHasItem`/`RS_GetItemCountI` читают NPC-main (`.inv`, pass 2) из `InventoryRuntime`; mutation-нативы остаются Hero-only (NPC/`0x10`/box → no-op); specials NPC-лута реализованы (D-060), restock — нет (D-055); entity type `0x10` (`EF_TRIGGER`, не `EF_INVCONTAINER` = type `8`) fallback-контейнеры не моделируются и возвращают 0; transfer-нативы реализованы (D-056); `RS_PassToTradePanel` (`0x700000D`) открывает read-only `TradeOverlay` (D-057), trade-мутации `0x5000006`/`0x5000007` остаются unsupported; `Signal`/`D_PlaySound` — service-level stubs, не поведенческий паритет | Phase 1a Task 3/4/6; Phase 1b1 Task 2–5; Phase 1b2a Task 2–5; Phase 1b2b1 Task 2–5; Phase 1b2b2b Task 2–5; Phase 1b2b3 Task 2–5; Phase 1b2b4a Task 2–5; D-051/D-052/D-055/D-056/D-057 |
| P3-10 | globals | типы/парсинг `.scr` | `globals.cpp:100-182` | real `zlato_vars.scr` | partial | неизвестные типы/кавычки | audit p2-p3 |
| P3-11 | диалоги | DialogSession | `dialog_session.cpp:12-73` | real demon | partial | покрыт один диалог | audit p2-p3 |
| P3-12 | диалоги | экран/клавиши/панель | `main.cpp:545-583` | screenshot tests | unverified | UI-раскладка порта | audit p2-p3 |
| P3-13 | SDB | parse signature/XOR | `sdb.cpp:7-26` | 315 файлов; 45 mounted | partial | counts/дубликаты не пинятся | audit p2-p3 |
| P3-14 | SDB | id → dialog text | `dialog_session.cpp:51-72` | real 2684/2686/2696 | partial | 12040 записей не sweep | audit p2-p3 |
| P3-15 | шрифт | TTF atlas | `font.cpp:204-440` | `fonts.scr` игнорируется | partial | оригинальные TTF не используются | audit p2-p3 |
| P3-16 | шрифт | normalization/wrap | `font.cpp:54-72,442-537` | только порт | unverified | GDI layout не извлечён | audit p2-p3 |
| P3-17 | шрифт | fallback | `font.cpp:539-562` | screenshot tests | partial | Windows-only; Android нужен TTF | audit p2-p3 |
| P3-18 | cp1251 | строки CS/SDB | `cs.cpp:33-41`; `sdb.cpp:24` | real Cyrillic | verified | undefined bytes не важны | audit p2-p3 |
| P3-19 | persons | параметры/навыки персоны, Hero stat-блок | `PersonRuntime`; `parse_hero_stats` | research §2–§7: 12 параметров/getter/setter RVA, skill id `0..26`, `BT_HERO` body `0x00C` + `0x128`/`0x12C`/`0x130`; unit + real `old_test.age.cs` (get/set reputation `40→38`) | partial | identity-кривая модификаторов (рантайм-таблица не загружена), `gate=0` default, `+0xF58` undead-gate не моделируются; 31 non-supported натива вне scope (28 unsupported + 3 vm_internal) | Phase 1b1 Task 1–5; D-050 |

## P3b — NPC `.inv` loot (Phase 1b2b2b, 2026-11-08)

| ID | Подсистема | Пункт | Реализация | Evidence | Статус | Пробел/задача | Источник |
|---|---|---|---|---|---|---|---|
| P3b-1 | `.inv` | парсер таблиц | `inv_table.cpp` | 238/238 реальных файлов, 11 543 item, 362 four-number skip в 10 файлах, 0 failures; грамматика §3 | verified | synthetic-строгость (незакрытая кавычка, длина токена, перепроверка header) — minor | STATUS 1b2b2b; D-055; research §3–§5 |
| P3b-2 | генератор | core initial spawn `FUN_1404b1c0` | `npc_loot.cpp` | research §15.2 (RVA/asm), независимый Python-референс, unit 11/11, real `l1_1` oracle (`174/218/323` — no-specials, `superseded` under true parity, D-059/D-060); specials-режим — analytic regression `l1_1` 174/287/0; live `l1_1` 0/N | partial | live oracle `0/N` (items captured=22 matched=22 mismatched=0; mods captured=14 matched=14 mismatched=0; 14/15 unique persons compared on l1_1, duplicate P744 collapsed first-wins; per-person pre-loot RNG, D-064); merge `+1` (`FUN_1404e3a4`) реализован (D-063); zero-divisor/`max_stack==0` — guards; уровень — EXP-эквивалент `+0x26c4` без Scout/Identify; specials реализованы (D-060), live-гейты закрыты (D-064) | research §15.2–§15.6/§11; D-055/D-059/D-060/D-062/D-064 |
| P3b-3 | контейнеры/запросы | NPC main `+0x10` + генерация при загрузке | `inventory_runtime.cpp`, `level_screen.cpp`, `main.cpp` | main = pass 2 читается `RS_TestPersonHasItem`/`RS_GetItemCountI`; SEF-порядок; тот же RNG в `LevelSimulation`; real `174/218/323` (no-specials, `superseded` under true parity, D-059/D-060); specials-режим `174/287/0` (D-060); live `l1_1` 0/N (D-064); Hero не изменён | partial | hot `+0xc` сохранён как NPC trade-контейнер (D-057); дубликаты first-wins; NPC add/remove no-op; save на уже загруженном уровне не перегенерирует; live oracle `0/N` (items 22/22, mods 14/14, mismatched 0/0; per-person pre-loot RNG, D-064) | research §15.3/§15.6/§11; D-055/D-059/D-060/D-062/D-064 |
| P3b-4 | specials | R4–R10 модификаторы | `specials.cpp`, `special_engine.cpp`, `npc_loot.cpp`, `glgame` | research `p3b2b2c-npc-loot-specials.md`: DB `scripts/item_class_specials/specials.scr` + hardcoded `IDSPEC/SPECF/T_*` в `GoldenLand.exe`, manager `DAT_14088df4 = *(host+0x84) = DAT_00469d54` (shared с Client); `FUN_14047284`/R4–R10/полный RNG-порядок реализованы (D-060); `l1_1` seed1 level1 analytic regression (18 кандидатов, 9 срабатываний, 12 модов, 1057→1329 draw, final `0x48CAA370`); production `mod_count` из ITM effects (`template.mod_count + generated`); `--no-specials` режим; binary32-модель specials (`assume_x87_single`, live CW `0x007F`/PC=24); inherited ITM effects копируются в runtime mods (`id=type`, `value=int32(amount)`, `flags`), `mod_count = effects.size() + generated` (D-062) | partial | live generation FPU-CW снят (`0x007F`), live price CW снят (`0x007F`, D-065); live NPC-mod oracle `0/N` (items 22/22, mods 14/14; D-064); `random_sign` парсится, но не читается генерацией/ценой (unverified только место применения); item flag `0x40`, time-slots 4–6 `unverified`; inherited ITM effects реализованы и сравниваются live-гейтом (ITM 420/938 подтверждены); merge/stacking (`FUN_1404e3a4`, D-063) и loot-window/quantity закрыты; no-specials oracle `174/218/323` под true parity `superseded` | research `p3b2b2c-npc-loot-specials.md` §0/§3–§7/§11; D-059/D-060/D-062/D-064/D-065 |
| P3b-5 | restock | regenerate во времени | не реализовано | `FUN_14048fac`; initial spawn только | missing | blocked: restock/regenerate после первого поколения вне scope | research §10.2; D-055 |

## P3c — inventory transfers (Phase 1b2b3, 2026-11-08)

| ID | Подсистема | Пункт | Реализация | Evidence | Статус | Пробел/задача | Источник |
|---|---|---|---|---|---|---|---|
| P3c-1 | transfer | `RS_PersonTransferItemI` (`0x5000001`) | `InventoryRuntime::transfer_item` | research §3 (`FUN_14048790`, RVA `0x48790`), §7 oracle slot0/slot2, real `l1_1.p387_poison_plotnik`; unit + real tests | partial | нет live-оракула; missing person/container — port `0`/false как в оригинале (не deviation); template guard: missing → продолжение с add-ошибкой, `max_stack==0` → non-terminating creation-loop; `count` truncation vs `ROUND`; append-порядок vs первый свободный слот; notify/`+0x18`/`FUN_1402ee60` не моделируются | research §2–§3/§7/§9; D-056 |
| P3c-2 | transfer | `RS_PersonTransferAllItemsI` (`0x5000003`) | `InventoryRuntime::transfer_all` | research §4 (`FUN_14048518`, RVA `0x48518`), §7 oracle; unit + real tests | partial | нет live-вызова (0 в `.cs`) и live-оракула; missing person — port `false`/no-op vs AV (null `entity+0x10`); missing container → `0` как в оригинале; abort при unmapped source (add-ошибка) и `max_stack==0` (non-terminating creation-loop); mode 1 не используется и не моделируется; notify/`+0x18` не моделируются | research §4/§7/§9; D-056 |
| P3c-3 | dispatch | transfer handlers/registry | `native_registry.cpp`; `InventoryAccess` callbacks | handler arity `3,3,3,0`/`3,3` из `Server.dll`; `NativeRegistry` 65 entries, 15 supported при D-056 (16 после D-057); unit + real P387 test | verified | семантика — P3c-1/P3c-2; trade IDs (`0x5000006`/`0x5000007`) остаются unsupported | research §2; D-056 |

## P3d — read-only trade overlay (Phase 1b2b4a, 2026-11-09)

| ID | Подсистема | Пункт | Реализация | Evidence | Статус | Пробел/задача | Источник |
|---|---|---|---|---|---|---|---|
| P3d-1 | dispatch | `RS_PassToTradePanel` (`0x700000D`) | `NativeServices::trade_panel`; `native_registry.cpp`; `glgame` callback | handler RVA `0x41558`, return `0.0`; `NativeRegistry` 16/65; unit tests + real `glgame --dialog-answer 0` (`tests/app/test_glgame_screenshot.cpp:962`); oracle log slot0/slot2 | verified | trade-мутации (`0x5000006`/`0x5000007`) не реализованы | research §5; D-057 |
| P3d-2 | UI/layout | trade panel 1024×768, assets, rows, filters, scroll, exit | `TradeLayout`/`TradeOverlay` (`src/app`) | `engineres/trade` (53 BMP), `scripts/ui/trade.scr`; per-id NPC filter Y `{94,94,95,95,95,95,95}`; unit + 1024×768 real screenshot (diff > 2 MB, top region > 100000 px) | partial | деньги/selected-name цвет/масштаб/позиция — invented UI values; интерактивность среднего/нижнего рядов закрыта P3e (1b2b4b); GDI-текст оригинала не сверен | research §2/§4; D-057; P3e |
| P3d-3 | данные | NPC trade = pass-1 `entity+0xC`; Hero main `entity+0x10`; money | `InventoryRuntime::trade_items`/`trade_money`; `NpcLootGenerator` сохраняет `loot.hot` | real `l13_1` slot0 `16/42142/117/43875`, slot2 `17/48908/140/122008`; asserted все NPC items и первые 12 Hero main | partial | client `FUN_1206EC98` invocation не трассирован (server/native source only); нет live-memory oracle; specials NPC-лута реализованы (D-060), live-гейты закрыты (D-064) | research §4.1/§6; D-055/D-057/D-060 |
| P3d-4 | поведение | selection/filter/scroll/exit; две money (buy/sell/Exchange — P3e) | `TradeOverlay` | unit hit-test/scroll/filter; real E2E dialog→overlay; regression `l1_1 --click-npc 13` | partial | buy/sell/confirm/цены перенесены в P3e (1b2b4b); NPC/hero-ряды фильтруются `gl::game::item_matches_filter` (inventory-группировка) — assumption, type→bit для trade не доказан; «all» не pressed при открытии; точная exit-команда `0x2B` не трассирована; списки — снимок на момент открытия | research §2.3/§4.4/§8; D-057; P3e |

## P3e — trade transactions (Phase 1b2b4b, 2026-11-09)

| ID | Подсистема | Пункт | Реализация | Evidence | Статус | Пробел/задача | Источник |
|---|---|---|---|---|---|---|---|
| P3e-1 | цена | `TradePrice` buy/sell (ITM/durability/skill, min 1, reciprocal, count) | `trade_price.cpp` | research §4.3/§9.1; unit (boat-trader oracle, durability/trunc/min/guard) | partial | binary32-модель (`assume_x87_single`) по live generation CW `0x007F` (PC=24/RC=nearest); live price CW `FUN_1206E8D0` снят (`0x007F`, D-065); modifier guard → unsupported; `gv_addon`/perks не моделируются; NPC modifier-free proof только slot0/slot2 | research §4/§8; D-058/D-062/D-065 |
| P3e-2 | buy/sell | whole-stack `buy_trade`/`sell_trade` | `InventoryRuntime` | research §3.2/§9; unit + real E2E | partial | нет persistent staging `+0x4E4/+0x4E8`; single-item path не реализован; duplicate stacks matched by item id+count; append-порядок; after-state analytic | research §2/§3; D-058 |
| P3e-3 | Exchange | `exchange_trade` net money, atomic errors | `InventoryRuntime::exchange_trade`; `TradeOverlay` | research §2.4–§2.5/§3; unit + real E2E slot0/slot2 | partial | staging — overlay quotes, нет server staging/rollback `0xD`; signed int32 net cap; client staging invocation не трассирован | research §2/§3/§6; D-058 |
| P3e-4 | UI/E2E | staging rows, net totals, hooks, screenshots | `TradeOverlay`; `glgame` | research §2.3/§4.6; `--trade-buy/--trade-sell/--trade-exchange`; screenshot diffs; E2E slot0/slot2; specials-mode E2E (D-060) | partial | after-state analytic (binary32, PC=24 — D-062); specials live-гейты `partial`; save не пишется | research §6/§8; D-058/D-060/D-062 |

## P4a — PAD/person/SEF/отрисовка NPC

| ID | Подсистема | Пункт | Реализация | Evidence | Статус | Пробел/задача | Источник |
|---|---|---|---|---|---|---|---|
| P4a-1 | PAD | header | `pad.cpp:196-250` | 276/276 | verified | — | audit p4 |
| P4a-2 | PAD | animation fields | `pad.cpp:103-122` | 276/276; live movement | verified | — | audit p4 |
| P4a-3 | PAD | crops/shadow tables | `pad.cpp:63-155` | 276/276 | verified (parse) | renderer crops игнорирует | audit p4 |
| P4a-4 | PAD | tail contract | `pad.cpp:162-193` | 276/276 | verified | — | audit p4 |
| P4a-5 | speed | `movement_x/y` = speed | `person.cpp:221-241` | live `FUN_1401fef8` | verified | единица времени — B10 | audit p4 |
| P4a-6 | render | anchor/crops | `person_render.cpp:20-55` | `formats.md` (не Client.dll) | partial | crops отбрасываются | audit p4 |
| P4a-7 | directions | 8/16-dir tables | `pad.hpp:66-71` | редактор | partial | mirroring не доказан | audit p4 |
| P4a-8 | person scr | `.scr` parse | `person_script.cpp:146-232` | 15/15 `l1_1` | verified (parse) | `level` не проверяется | audit p4 |
| P4a-9 | SEF | persons fields/count | `sef.cpp:195-304` | 261/261; 16 `l1_1` | verified (`l1_1`) | нет corpus-wide count | audit p4 |
| P4a-10 | SEF | `literary_name` `+0x40/44` | не парсится | live | unverified | поле отбрасывается | audit p4 |
| P4a-11 | загрузка | `rt_stay`/`tb_stay` fallback | `person.cpp:162-249` | реальные данные | partial | порядок выбора не доказан | audit p4 |
| P4a-12 | placement | cell centre − anchor | `level_simulation.cpp:60-69` | live `FUN_140222d0` | partial | `-anchor` не доказан | audit p4 |
| P4a-13 | idle | frame index | `person_render.cpp:11-18` | port tests | partial | restart/phase не извлечены | audit p4 |
| P4a-14 | directions | SEF strings → 0..7 | `person.cpp:55-73` | live `FUN_1401fb1c` | verified | — | audit p4 |
| P4a-15 | порядок | statics → persons, без Y-sort | — | — | superseded | заменено A7/D-036 | audit p4; A7 |
| P4a-16 | тень | identity rows/anchors | `level_screen.cpp:392-412` | port tests | partial | состав тени не доказан | audit p4 |
| P4a-17 | ошибки | warn+skip person | `person.cpp:83-192` | только порт | unverified | fallback оригинала | audit p4 |

## P4b — маршруты/скорость/RNG

| ID | Подсистема | Пункт | Реализация | Evidence | Статус | Пробел/задача | Источник |
|---|---|---|---|---|---|---|---|
| P4b-1 | route types | 0..5 mapping | `person_movement.cpp:13-25` | live `FUN_1401f9bc` | partial | неизвестные → stay без warning | audit p4 |
| P4b-2 | MOVED | index advance | `level_simulation.cpp:250-307` | live + A2/D-031 | superseded | закрыто A2 | audit p4; D-031 |
| P4b-3 | MOVED_FLIP | ±1 coin | `level_simulation.cpp:301-405` | live + A1/A2; D-053 (float coin), D-054 | verified | формулы/seed verified; поток не непрерывен между уровнями; NPC-loot specials/per-person RNG реализованы (D-060/D-064), live-гейты закрыты | audit p4; D-031; D-053; D-054 |
| P4b-4 | RANDOM_RADIUS | вокруг spawn | `level_simulation.cpp:256-289` | live `FUN_1401c2a0`; A3/D-032 | superseded | закрыто A3 | audit p4; D-032 |
| P4b-5 | RANDOM | вокруг текущей | `level_simulation.cpp:256-289` | live; A3/D-032 | superseded | закрыто A3; C12 остаётся | audit p4; D-032 |
| P4b-6 | STAY | возврат к spawn | `level_simulation.cpp:260-316` | A4/D-035 | superseded | закрыто A4 | audit p4; D-035 |
| P4b-7 | STAY_ROTATE | поворот на месте | `level_simulation.cpp:278-305` | A4/D-035; RNG D-053 (truncation/float), D-054 | partial | `rand(10,25)` truncation/seed verified; длительность `SET_DIRECTION` = 500 мс — порт; поток не непрерывен; NPC-loot specials/per-person RNG реализованы (D-060/D-064), live-гейты закрыты | audit p4; D-035; D-053; D-054 |
| P4b-8 | delay | `<500` без паузы | `level_simulation.cpp:129-164` | live `FUN_1401c378` | partial | fallback 500 мс — порт | audit p4 |
| P4b-9 | delay | `rand(min..max)` | `level_simulation.cpp:106,156,221-247` | live `FUN_140061e4`; D-053 (truncation, inclusive), D-054 | verified | формулы/seed verified; поток не непрерывен между уровнями; NPC-loot specials/per-person RNG реализованы (D-060/D-064), live-гейты закрыты | audit p4; D-053; D-054 |
| P4b-10 | speed | `iso_speed*1000/(go*0.8)` | `level_simulation.cpp:180-182` | live; A5/D-033 | verified | 35 Гц интеграция | audit p4 |
| P4b-11 | speed | изо-формула | `person_movement.cpp:88-94` | live | verified | — | audit p4 |
| P4b-12 | arrival | `<4 px`, snap | `level_simulation.cpp:183-200` | live-замер | partial | extra `distance<=step` | audit p4 |
| P4b-13 | direction | 16-way thresholds | `person_movement.cpp:7-75` | live `FUN_1402085c` | verified | нормализация 10..25 | audit p4 |
| P4b-14 | direction | 16↔8 maps | `person_movement.cpp:77-86` | live | verified | — | audit p4 |
| P4b-15 | RNG | CRT `rand` | `MsvcRandom` | live `_rand`; D-053 supersedes D-030, D-054 | verified | формулы truncation/float/seed verified; `timeGetTime` недетерминирован (порт — `steady_clock` ms); поток не непрерывен между уровнями; NPC-loot specials/per-person RNG реализованы (D-060/D-064), live-гейты закрыты | audit p4; D-053; D-054 |
| P4b-16 | tick | 60 Гц vs 35 Гц | `level_simulation.cpp:16,143-150` | live `sv_fps=35` | verified (const) | интеграция 1/60 — порт | audit p4; A5 |
| P4b-17 | init | начальная цель/пауза | `level_simulation.cpp:113-140` | только порт | unverified | spawn-поза/тайминг | audit p4 |
| P4b-18 | fail | replan каждый тик | `level_simulation.cpp:194-342` | только порт | unverified | число retry/сдвиг цели | audit p4 |

## P4b2 — проходимость/A*/occupancy

| ID | Подсистема | Пункт | Реализация | Evidence | Статус | Пробел/задача | Источник |
|---|---|---|---|---|---|---|---|
| P4b2-1 | grid | word `relief\|sound<<16` | `walk_grid.cpp:17-28` | live `FUN_00426234` | verified | — | audit p4 |
| P4b2-2 | grid | column-major chunks | `lvl.cpp:224-243` | live reconstruction | verified | — | audit p4 |
| P4b2-3 | grid | sub-tile bit | `walk_grid.cpp:21-29` | live + unit | verified | — | audit p4 |
| P4b2-4 | grid | `l1_1` 18028/51520 | `walk_grid.cpp:10-33` | 0/51520 live | verified | — | audit p4 |
| P4b2-5 | grid | runtime 331 клетка | не моделируется | live | missing | двери/скрипты меняют grid | audit p4; A8 |
| P4b2-6 | LOS | Bresenham | `pathfinder.cpp:31-48` | live `FUN_14012d4c` | partial | start-cell occupancy не описана | audit p4 |
| P4b2-7 | A* | step cost 1 (orig 10) | `pathfinder.cpp:84-89` | research | partial | нормализация 1:1 | audit p4 |
| P4b2-8 | A* | heuristic `max+0.375*min`, w=1.2 | `pathfinder.cpp:21-27` | `0.375` RVA | partial | weight derived | audit p4 |
| P4b2-9 | A* | диагонали без ортогоналей | `pathfinder.cpp:16-90` | live | verified | — | audit p4 |
| P4b2-10 | A* | neighbour order/tie-break | `pathfinder.cpp:66-89` | нет evidence | unverified | равные пути | audit p4 |
| P4b2-11 | occupancy | current tile, `u8` | `level_simulation.cpp:344-391` | live `DAT_14088dac` | partial | owner/id семантика | audit p4 |
| P4b2-12 | occupancy | goal exempt | `level_simulation.cpp:372-397` | нет evidence | unverified | цель занята другим NPC | audit p4; D-032/D-034 |
| P4b2-13 | collision | occupancy-only | `level_simulation.cpp:194-216` | live `FUN_14020a18` | verified | — | audit p4 |
| P4b2-14 | jitter | no walk re-check | `level_simulation.cpp:194-216` | port fix | verified (port) | симптом оригинала не наблюдался | audit p4 |
| P4b2-15 | spawn | blocked spawn | `level_simulation.cpp:41-141` | нет evidence | unverified | `Kolbasens` на blocked | audit p4 |
| P4b2-16 | route | blocked first cell `oficer1` | `level_simulation.cpp:294-342` | A2/D-031 | superseded | закрыто A2 | audit p4; D-031 |
| P4b2-17 | RANDOM | 3-failure abandonment | удалено | D-032 | superseded | закрыто A3 | audit p4; D-032 |
| P4b2-18 | deadlock | нет доказательства | — | нет теста | unverified | возможна взаимная блокировка | audit p4 |
| P4b2-19 | tile map | `lround((x-6)/12)` | `level_simulation.cpp:18-23` | только порт | unverified | округление оригинала | audit p4 |
| P4b2-20 | debug | walkable overlay | `level_screen.cpp:457-470` | debug only | verified (debug) | не gameplay | audit p4 |

## P4c — клик → диалог (принят 2026-10-24)

| ID | Подсистема | Пункт | Реализация | Evidence | Статус | Пробел/задача | Источник |
|---|---|---|---|---|---|---|---|
| P4c-1 | hit-test | клик по PAD-кадру NPC | `level_click` | manual gate | verified | — | STATUS P4c |
| P4c-2 | путь | hero spawn/путь/AABB | `Hero`/`HeroController` | manual gate | verified | — | STATUS P4c |
| P4c-3 | диалог | локальное открытие из `scr_dialog` | `DialogOverlay` | real `l1_1` | verified | server `0x12` не реализован | STATUS P4c |
| P4c-4 | interact | 6-осевая формула | AABB | `Client.dll 0x120b2fb8` | unverified | точная формула не извлечена | STATUS P4c, D-040 |
| P4c-5 | визуал | PAD Вертаса | hero-маркер | live | superseded | заменено P4d (wear) | STATUS; D-040/D-041 |

## P4d — hero equipment/render (принят 2026-10-25/11-04)

| ID | Подсистема | Пункт | Реализация | Evidence | Статус | Пробел/задача | Источник |
|---|---|---|---|---|---|---|---|
| P4d-1 | HAD | парсер кадров/колонок/anchor | `parse_wear_had` | real `tb_stay`/`tb_go` | verified | — | STATUS P4d |
| P4d-2 | IAD | блоки/crop/shadow | `parse_iad` | real `dospeh_kamen` | partial | точные anchors/crop не все сверены | STATUS P4d |
| P4d-3 | SEQ | порядок слоёв | `parse_wear_seq` | real | partial | покрытие корпуса не пинится | STATUS P4d |
| P4d-4 | composer | `FUN_0042279C` | `compose_wear_body` | golden FNV slot0 idle | verified | — | STATUS P4d; D-043 |
| P4d-5 | shadow | destination stride HAD | `compose_wear_shadow` | regression + screenshot | verified | — | STATUS P4d |
| P4d-6 | draw | mirrored draw origin | `person_body_draw_x` | live PID 22800 | verified | ±1 px shadow anchor ниже порога | STATUS P4d |
| P4d-7 | anim | hits/die/attack/run | не выбираются | — | missing | `tb_stay`/`tb_go` только | STATUS P4d |
| P4d-8 | outfit | set A/B switch | set A | slot0/slot2 | missing | переключение не доказано | STATUS P4d/P5a |
| P4d-9 | shadow | точные anchors/пиксельный паритет | — | визуальный gate | partial | полная сверка не сделана | STATUS P4d |

## A8 — cell masks (parity accepted 2026-11-04)

| ID | Подсистема | Пункт | Реализация | Evidence | Статус | Пробел/задача | Источник |
|---|---|---|---|---|---|---|---|
| A8-1 | masks | `BLK_MDSC` → mask CSX | `LevelMask` | `mask_45` 182090 px | verified | — | STATUS A8; D-037 |
| A8-2 | masks | grid из LVL (`flags/mask`) | `Level::MaskCellGrid` | `GoldenLand.exe FUN_00426490` | verified | — | STATUS A8; D-044 |
| A8-3 | masks | строка `person_y/18` + mask id | `draw_rect_masks` + `select_column_masks` | hook `FUN_1202BC54`; right-scan `x >= renderer+0x9588` (`0x1202bc54`); per-column/subcell id `0x839c[sub*0x3c+col*4]` (`0x1202f17c`) | verified | P1-12e (D-147, 2026-12-15): condition + per-column fix; unit/real `l6_2_2` row52 col80/82, `glview_screenshot` 11/11, full `ctest` 23/23 | STATUS A8; a8-mask-parity; D-147 |
| A8-4 | masks | multi-cell occupancy | одна клетка | — | missing | большие спрайты | STATUS A8 |
| A8-5 | masks | runtime/alt masks | `LvlMask.flags`/`LevelMask.alt_image` (`lvl.cpp`/`level_loader.cpp`); `MaskCellGrid.alt`+`rebuild_door_masks` (`door_runtime.cpp`); `CellMaskSelection.alt` (`mask_selection.cpp`); alt texture/draw (`level_screen.cpp`) | `FUN_1202f17c` alt-выбор по runtime-биту `0x40000000` (`[+0x114]` alt / `[+0x110]` primary); `FUN_1202b4b0` ставит бит при close, снимает при open по клеткам **alt-группы** (5-я строка `BLK_DOOR`); loader `[+0x114]` при `BLK_MDSC flags&1` (stride `0xC8`) | verified | alt=closed/primary=open, tile→chunk `/2`; **P1-12c research (D-145):** `alt_*` клетки вместо `cg_*` (`l6_2_2` 133 vs 10; корпус 22429 vs 5481) — исправлено **P1-12d (D-146)**; save-restored door state P2 residual | STATUS A8; p1-12-alt-masks-triggers.md; doors-visual-open-close.md; D-142/D-143/D-145/D-146 |
| A8-6 | masks | маски только персонажи | `LevelScreen` | manual gate | verified | статики не маскируются | STATUS A8 |

## P5a — save → outfit (принят 2026-11-04)

| ID | Подсистема | Пункт | Реализация | Evidence | Статус | Пробел/задача | Источник |
|---|---|---|---|---|---|---|---|
| P5a-1 | save | header+zlib+`BT_HERO` | `decode_save_body` | 28 save, 0/N | verified | 32 MiB/first `BT_HERO`/BOM отложены | STATUS P5a |
| P5a-2 | items | item → TECH → group | `tech_names.sdb` | 18/18 assets slot0/2 | verified | — | STATUS P5a; D-042 |
| P5a-3 | outfit | resolver + apply | `resolve_hero_outfit` | real + manual gate | verified | — | STATUS P5a |
| P5a-4 | outfit | set A/B switch | set A | — | missing | не доказано | STATUS P5a |
| P5a-5 | parser | deferrals | — | — | partial | 32 MiB/first `BT_HERO`/BOM | STATUS P5a |

## P5b1 — read-only inventory UI (2026-11-05)

| ID | Подсистема | Пункт | Реализация | Evidence | Статус | Пробел/задача | Источник |
|---|---|---|---|---|---|---|---|
| P5b1-1 | inventory | 3 контейнера `BT_HERO` | `parse_hero_inventory` | slot0 `8/117/11`, slot2 `9/140/11` | verified | — | plan P5b1; tests |
| P5b1-2 | catalog | ITM/SDB/icons | `ItemCatalog` | 296/296 items | verified | — | research P5b1 |
| P5b1-3 | UI | 167 объектов/фильтры/панель | `InventoryOverlay` | research + screenshot tests; manual gate PASSED 2026-11-05 | verified | — | research P5b1; D-045/D-046/D-047 |
| P5b1-4 | actions | use/drop/equip | не реализовано | — | missing | вне read-only scope | spec P5b1 |

## P8 — аудио (parity audit 2026-12-10, D-124)

Срез программы полной ре-верификации (D-124). Evidence — `parity-audit-p8-2026-12-10.md`
(статика по `Client.dll`/`Server.dll`/`GoldenLand.exe`/`dare.dll`/`dsound.dll`,
данные `l1_1`, read-only live `--audio-scan`). Открытые пробелы и приёмка —
`STATUS.md` → «P8 audit backlog» (P8-B1…B17; `P8-B13` не определён — номерной
пропуск).

| ID | Подсистема | Пункт | Реализация | Evidence | Статус | Пробел/задача | Источник |
|---|---|---|---|---|---|---|---|
| P8-1 | import/init | Client импортирует/вызывает DARE | замена: SDL2 `AudioDevice` | `Dare.dll` IAT `0x120F501C`, 31 импорт; thunks `0x120D2458–0x120D250C` | verified | архитектурная замена (DARE не часть порта) | audit §2.1 |
| P8-2 | dialog | `D_PlaySound` (`0x1000007`) + диалог | `native_registry.cpp:348-351`; `sound_bank.cpp:17-61`, `main.cpp:1028-1034` | Server id→handler `0x1000007`→`0x1403FCEC`; `sounds\dialogs\%s.wav` `0x120A12B6`→`0x120BFBA4`/`0x120BF928` | verified | бинд ID — в `Server.dll`; `speak_vol applied to dialog gain (B11)` | audit §2.2 |
| P8-3 | path | резолвер аудио-пути `.wav`→`.ogg` | `audio_path.cpp:7-24` | `0x120BEF2C`; `.wav` `0x121320A0`→`.ogg` `0x121320A8`; порядок подтверждён | verified | — | audit §2.3 |
| P8-4 | config | `gv_sound_*` слоты/дефолты | `main.cpp:1002-1003` | `0x120029A7–0x12002A0E`: effect=100, speak=100, music=35, eax=1, fading=300 | verified | `speak_vol` читается/применяется — P8-B11 closed (D-135); `eax` — no-op, D-126; `fading` не читается (ambient fade 1000 ms — P8-B17/D-132) | audit §2.4 |
| P8-5 | SENV | `BLK_SENV` 48B→0x3c | `parse_lvl`→`LvlEnvironment`; `test_audio_real.cpp:44-75` | `GoldenLand.exe` RVA `0x84CA8`/VA `0x484CA8`, xref `0x4272AA`; live `l1_1` 4 записи 1:1 | verified | парсер `[0x46D864]` разрешён 2026-12-11 (D-133 → `Client.dll 0x120BDBC0`, `48B→0x3C`, совпал с портом); `mech a` live `0` = Client zeroing `0x120BE05D` для `c&0x80` → P8-B14/B16 закрыты (D-129; порт обнуляет loop `interval_min/span`) | audit §2.5/§P8-LIVE |
| P8-6 | listener | camera mode/z/orientation | `Mixer::set_listener`; `glgame` `camera_listener_mode`=2 (`main.cpp:660-686`) | `0x120BCD1C` mode `+0x34`; live `l1_1` mode2 z=30, front `(0,0,-1)`, top `(0,-1,0)` | verified | mode 2 (z=30, front/top) смоделирован — P8-B12 закрыт (D-125) | audit §2.6/§P8-LIVE |
| P8-7 | music | music/day-night resources | `soundscape.cpp:27-155` (два sample-loop клипа, continuous `f`/`1-f`, 1000 ms); `audio_stream.cpp` (music stream) | `StreamCreateFile@20` `[0x120F5030]`; day/night `SampleLoad` type 0; continuous factor `FUN_120afcac`/1000 ms (research `p8b3-daynight-policy.md`); flags `&0x4`=loop (`0x100073AB`) | verified | порт эквивалентен: два loop sample-клипа, `ambient_vol*f`/`*(1-f)` каждый тик, 1000 ms, без порога 0.5 — P8-B17 закрыт (D-132); `MusicHandleEvents` — called via WndProc msg 0x8001 (B4, research `p8-p3-residuals.md`) | audit §2.7; research `p8b3-daynight-policy.md`; D-132 |
| P8-8 | scheduler | a,b/flags/timers/group | `ambience.cpp:90-271` | `0x120BC5A4`; timers `+0x74/+0x78`; live a/b/c/d; flags `0x1..0x100` = SENV-запись (`0x1` night,`0x2` day,`0x4` random-pos,`0x8` random-int,`0x40` 2D,`0x80` loop,`0x100` VAM; `0x10` unverified/out-of-scope) | verified | биты `+0x34` сведены (D-127, P8-B9); group `+0x38` modeled — уникальные ids, matured-window start, eligible random pick, `60000` ms cutoff, FPU truncate; P8-B10b closed (D-137); оригинал также обрабатывает `group==0` в общем цикле, порт держит non-group отдельно (отклонение); loop обнуляет `interval_min/span` при `c&0x80` — совпадает с оригиналом, P8-B14/B16 закрыты (D-129) | audit §2.8/§P8-LIVE; research `p8b9-scheduler-flags.md`, `p8b14-mech-interval.md`, `p8b10b-ambient-groups.md`, `p8-p3-residuals.md` §B10 |
| P8-9 | volume | `vol_a` EAX/`cfg`/effect volume | `ambience.cpp:64,153-165` (vol_b×effect) | `cfg=[0x12106B08]+0x8C`; `vol_b +0x20`×effect; live effect=100 | verified | EAX-mix (`vol_a`) — no-op, D-126 | audit §2.9/§P8-LIVE |
| P8-10 | DARE 3D | API mapping/аргументы | `mixer.cpp:407-443`, tangent pan `:52-72` | `dare.dll` `0x10008D70`/`0x10005D70`/`0x10005C20`/`0x10005570`/`0x10007340` | verified | extra args named (B6): `SamplePlay3DEx(handle,vec3*,vec3*,vec3*,start_offset,frequency,volume,loop)`, `StreamPlay(handle,flush,flags,volume)`; точная 3D-роль a2/a3/a4 не установлена (research `p8-p3-residuals.md` §B6) | audit §2.10 |
| P8-11 | DS3D | distance/pan | `mixer.cpp:410-442` | `dsound.dll` distance `0x25ec0`, pan `0x2610e`, tan-law `0x2656d`; константы сверены; DARE probe `speaker_config=0x00000008` (enum 8 = STEREO\|WIDE) 3× | verified | speaker geometry `[-90,+90]` подтверждена (P8-B5/D-130); общая rolloff-формула `min/(min+rolloff*(d-min))` реализована — P8-B8 closed (D-134) | audit §2.11; research `p8b5-ds3d-geometry.md`, `p8-p3-residuals.md` §B8 |
| P8-12 | EAX | EAX/occlusion/doppler/cone | не моделируется | `SetEAXParameters@16` `0x120BD6B0` (gated `gv_sound_eax`); `ChannelSetEAXMix@8` `0x120BD4AF`; cone=360; нет occlusion/doppler; dsound probe 2026-12-11 (`6B6220AF…9671B5`): `QuerySupport` `E_NOTIMPL`/`support=0` для GUID1 `0xB/2/5/6`, GUID2 `4` → EAX no-op на этой системе | verified | EAX-реверб — no-op на этой системе (P8-B7 закрыт, D-126); порт без reverb | audit §2.12; research `p8b7-eax.md` |
| P8-13 | port | реализация/тесты | `src/audio`, `tools/glgame` | 8 экв./3 partial/1 gap (§6); `gl_audio_tests`, `gl_audio_real_tests` | partial | P8-B10 partially closed: groups modeled, P8-B10b closed (D-137; group-0 separate-path deviation); P8-B8/B11 закрыты (D-134/D-135); **P8-B17 закрыт — P8-B3 закрыт (D-132)**; loop `a` закрыт — P8-B14/B16 (D-129; P8-B7/B9/B12/P8-B14/P8-B16 закрыты: D-126/D-127/D-125/D-129) | audit §6; D-128/D-129/D-131/D-132/D-134/D-135/D-137 |
| P8-14 | manual | audible gates P8a–P8d | — | `STATUS` P8a–P8d: pass пользователя нет | unverified | manual gates `open` (пользователь) | audit §7 |
| P8-15 | Android | audio readiness | `audio_device.cpp:49-76` | SDL2 backend; open-once, нет lifecycle | partial | pause/resume/reopen/focus → P9 | audit §8 |

## Не реализовано (P5b2+)

| ID | Подсистема | Пункт | Реализация | Evidence | Статус | Пробел/задача | Источник |
|---|---|---|---|---|---|---|---|
| P5b2-1 | inventory | paper-doll overlays | не реализовано | отложено P5b1 | missing | ITM `puppet_name` + layer masks | STATUS P5b1 |
| P5b2-2 | P5 | бой/магия/предметы | — | — | missing | нужен RE каждой системы | PROJECT |
| P6 | мир | карта/квесты/дневник/торговля | `quest_runtime.cpp` | D-094: quest/stage string state + 5 нативов `0x7000000..4`, `0.0`; time-events 0x7000005..7 and trigger 0x9 supported (D-096/D-097); save/UI не сделаны | partial | — | P6a1/P6a2/P6a3 |
| P7 | UI | все экраны/тач | — | — | missing | — | PROJECT |
| P9 | Android | APK/жизненный цикл/тач | — | — | missing | — | PROJECT |
| P10 | паритет | кампания/баланс | — | — | missing | — | PROJECT |

## Итог

> Исторический снимок на 2026-11-13 (до P8-аудита D-124). Строки P8-1…P8-15
> добавлены 2026-12-10 (раздел «P8 — аудио») и в счётчики ниже не входят;
> актуальные статусы P8 — в том разделе/`STATUS.md` backlog.

Всего строк: **174** (пересчёт 2026-11-13 после P2-9a/b). По статусам
(old -> new, P2-9a/b): `verified` 51 -> 51, `partial` 75 -> 75,
`unverified` 22 -> 22, `missing` 15 -> 15, `contradicted` 1 -> 1,
`superseded` 10 -> 10 (P2-9 остаётся `partial`: гейт реализован, U1/pause
не закрыты; 174 строки). Историческая запись research-этапа: `partial`
74 -> 75, `contradicted` 2 -> 1. Примечание: базовая сводка содержала
off-by-one (`73/16` вместо фактических `74/15`); здесь исправлено.

Native dispatch infrastructure (Phase 1a): `NativeRegistry` 65/65 +
`GameScriptHost`. Phase 1b1 добавляет три person-натива, Phase 1b2a — три
inventory-натива (queries), Phase 1b2b1 — два mutation-натива, Phase
1b2b3 — два transfer-натива, Phase 1b2b4a — `RS_PassToTradePanel`;
Phase 1b2b4b — trade transactions (runtime/overlay, новых нативов нет):
итого 34 supported, 3 vm_internal, 28 unsupported. Из 31 non-supported 37
unsupported требуют подсистем (Hero-inventory закрыт; NPC core `.inv`
loot — Phase 1b2b2b; specials реализованы — Phase 1b2b2d/D-060; live
NPC-loot oracle закрыт (0/N, Phase 1b2b2f/D-064); restock/box — blocked); 3
vm_internal — внутренние ID VM.

`contradicted`: **P1-3 closed 2026-12-13 (D-140) → `verified`** (ADSC `number`
maps to `anim_<number>.csx`/`lao[number]`; tests `l1_1/l3_2/l4_1/l4_2/l89_1_a`).
**P0-19/P0-16 closed 2026-12-14 (D-141) → `verified`** (floor frame slicing +
`delay==0→1`; tests `test_csx_frames.cpp`/`test_animation.cpp`). After D-141 the
P0–P1 live tally was **19 verified / 11 partial / 1 unverified / 0 contradicted /
1 superseded (32)** (D-138 16/12/1/2/1 → D-139 17/12/1/1/1 → D-140 18/12/1/0/1
→ D-141 19/11/1/0/1; P0-16 was already `verified (parse)` pre-fix, so its
closure tightens the label without a +1; plan's projected 20/10 counted it as a
partial→verified move, which it was not); the 174-row numbers above are a
2026-11-13 snapshot. **P1-12 closed 2026-12-14 (D-143) → `verified`** after the
D-142 research and P1-12a alt-mask render implementation (closed→alt/open→
primary; tests `gl_assets` 295/295, `gl_game` 571/571, real `l6_2_2`,
`glview_screenshot` 11/11). **Temporarily downgraded 2026-12-15 (D-145):** P1-12c research
found alt toggle uses `alt_*` group cells (not `cg_*` used by port) → P1-12
`partial`, A8-5 `partial`, P1-2 `partial` (visibility `flags` bit1 ignored;
static order by file not `number`); **restored 2026-12-15 (D-146)** by P1-12d
fix (stats visibility bit1 + `alt_*` cells + file order; `gl_game_tests` 573/573,
`gl_assets_real_tests` 10/10, `glview_screenshot_tests` 11/11, full `ctest`
23/23, 1921.57 s). The live P0–P1 tally (original 32 rows) is now
**20 verified / 10 partial / 1 unverified / 0 contradicted / 1 superseded
(32)** (D-138 16/12/1/2/1 → D-139 17/12/1/1/1 → D-140 18/12/1/0/1 →
D-141 19/11/1/0/1 → D-143 20/10/1/0/1 → D-145 18/12/1/0/1 → D-146
20/10/1/0/1; snapshots are historical); manual visual gate `l6_2_2` PASSED (user, 2026-12-15).
`P2-9` (60 Гц vs 28 ms gate) остаётся
`partial`: research и P2-9a/b реализация (D-068) закрыли модель гейта
(28 ms, один тик на кадр, без catch-up/clamp, один sim step), но U1 (host
frame time/эффективный период) и pause/gate interaction (port choice)
не закрыты, поэтому `verified` не заявляется.
`missing` включает новые системы P5b2+ и отсутствующие P4d/P5a-состояния.

Блокеры паритета, требующие отдельных spec/plan в порядке приоритета:

1. `P3-9`: 28 unsupported натив без подсистем
   (lifecycle/party/остаток inventory/quests/time/world); 3 `vm_internal` —
   внутренние ID VM; VM-часть закрыта Phase 1a, person-параметры — Phase 1b1,
   Hero-inventory queries — Phase 1b2a, Hero-inventory mutations — Phase
   1b2b1, inventory transfers — Phase 1b2b3, read-only trade — Phase 1b2b4a,
   trade transactions (buy/sell/Exchange) — Phase 1b2b4b
   (Trade/`PassToTradePanel` и trade-обмен поддержаны; trade-нативы
   `0x5000006`/`0x5000007` — нет); NPC core `.inv` loot — Phase 1b2b2b
   (specials реализованы Phase 1b2b2d/D-060; live NPC-mod oracle закрыт
   (0/N, Phase 1b2b2f/D-064), live price CW закрыт 2026-11-12/D-065; restock/box —
   blocked, D-055).
2. `P2-15`: save payload/write/load.
3. `P2-9`/`P4b-16`: 28 ms gate implemented (P2-9a/b/D-068); residual U1
   host frame time и pause/gate port-choice.
4. `P4a-6`/`P4a-12`/`P4a-13`: PAD crops/anchors/animation phase.
5. `P4c-4`: 6-осевой `CanInteract`.
6. `P4b2-5`: runtime walk-grid mutations (`A8-5` runtime/alt masks closed 2026-12-14, D-143).
7. `P5b2`+: новые системы.
