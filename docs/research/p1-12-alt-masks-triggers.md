# P1-12 — alt-маски и trigger-спрайты: research

Дата: 2026-12-14. Статус: research gate P1-12 (D-138), read-only.
Production-код/тесты не менялись; данные игры не коммитились. Метод: статика
`Client.dll` / `GoldenLand.exe` (`llvm-objdump`, `llvm-strings`, `llvm-readobj`),
временный harness по всем 175 `.lvl` (вне репозитория, `%TEMP%`) и текущий код
порта.

## 0. Ключевой результат (TL;DR)

- **Alt-маски используются в обычном игровом рендере**, а не только в debug.
  Отдельный массив `[container+0x114]` (stride `0xC8`) читается в той же
  per-subcell A8-функции `FUN_1202f17c`, что рисует обычные маски; выбор
  alt/primary — по биту `0x40000000` в runtime-флаге subcell. Бит ставится/снимается
  при смене состояния дву­состояйного объекта (класс, грузящий `door_open.ssh` /
  `door_close.ssh`) через `FUN_12038d38 -> FUN_1202b4b0`. **Outcome A**.
- **Trigger-спрайты `trigger_*.csx` Client не грузит и не рисует.** Путь
  `levels\pack\%s\bitmaps\triggers\trigger_%d` есть только в `GoldenLand.exe`
  (host level loader `0x425fac`), у Client его нет; `r_triggers_show`/`d_triggers`
  в Client и в host **только регистрируются, но нигде не читаются**. Т.е.
  trigger-спрайты — host/editor/debug-residual (P4/editor), не P1 Client render.

## 1. Файлы / ревизии

| Файл | SHA-256 | ImageBase |
|---|---|---|
| `Client.dll` | `FBF213B4B820E767A529556D0F7E4D29EE2202E7E39C3E49043F49D55DAB5C16` | `0x12000000` |
| `GoldenLand.exe` | `7854019E6C0A6C2BFDE6425C5799AFCA654D174A31CDAA7A624C3E17842109FF` | `0x00400000` |

`RVA = VA − ImageBase`. Для `.data1` `Client.dll`: `VA = ImageBase + file + 0x1b000`;
для данных `GoldenLand.exe`: `VA = ImageBase + file + 0x33000` (оба подтверждены
совпадением имён строк в дизассемблере).

## 2. `BLK_MDSC` flags sweep — 175/175 LVL

**Метод.** Временный harness `%TEMP%\opencode\p1-12\flags_sweep.cpp` (линкуется с
`build\libgl_assets.a` + `libminiz.a`, in-memory `GameVfs`). Обходит все
`levels/lvl/*.lvl` (175), находит ASCII `BLK_MDSC`, читает `size:u32` (LE), затем
payload: `count:u32` + `count x 16 B`. Entry = `(flags:u32, number:u32, x:u32,
y:u32)` (порт `lvl.cpp:57-62` читает первый u32 как `padding`). Считаются: всего
entries, `flags & 1`, `number == 0xFFFFFFFF` (sentinel), гистограмма `flags`,
число уровней с `flags&1`, а также наличие
`levels/pack/<pack>/bitmaps/masks/alt/mask_<number>.csx` для `flags&1`-записей.
Harness не коммитится.

**Вывод (точный):**

```
levels_total=175 mdsc_found=175
total_entries=5036 flags1=110 sentinel_number_FFFFFFFF=34 levels_with_flag1=42
alt_files=157 flagged_alt_exists=110 flagged_alt_missing=0
flag_hist: [0x0]=4926 [0x1]=109 [0x3]=1
```

| Метрика | Значение | 0/N |
|---|---:|---|
| Уровней с `BLK_MDSC` | 175 / 175 | 0 |
| Всего mask-entries | 5036 | — |
| `flags & 1` (alt-условие) | 110 (109×`0x1` + 1×`0x3`) | — |
| `number == 0xFFFFFFFF` (sentinel) | 34 | — |
| Уровней с ≥1 `flags&1` | 42 | — |
| `flags&1` с существующим alt-файлом | 110 / 110 | 0 |
| Всего alt-файлов `maps/masks/alt/mask_*.csx` | 157 | — |

Согласуется с prior audit (P1-9/P1-10: 34 `mask_4294967295` на 175 pack).
34 sentinel-entries имеют `flags==0` и не входят в `flags1`.

## 3. Alt-загрузчик — куда сохраняется и при каких условиях

Загрузчик — `FUN_1202a9d4` (`RVA 0x2a9d4`, size 2022; alt-ветка
`0x1202ac85..0x1202ad9c`). Строит два параллельных массива mask-элементов
(stride **`0xC8` = 200**):

- **primary**: база `[this+0x110]` (аллокация `N*0xC8+4`, счётчик в `[alloc]`);
- **alt**: база `[this+0x114]` (аллокация в `0x1202ac2f`, сохранение базы —
  `0x1202ac78: mov [edx+0x114], eax`).

`N = max(number)+1` (цикл `0x1202aa26..0x1202aa72`; sentinel `-1` пропускается).
Alt-элемент **сам является CSX-объектом** (тот же layout, что primary); отдельного
поля «alt-текстура» нет — вся CSX кладётся в `alt_array[number]` (offset
`number*0xC8` от `[this+0x114]`).

**Условия/края alt-ветки (`0x1202ac85..0x1202ad9c`):**

| Адрес | Инструкция | Смысл |
|---|---|---|
| `0x1202ac92` | `mov ecx,[0x12110f3c]; push ebx; call [eax+0x20]` | описание маски по индексу `ebx` |
| `0x1202ac9e` | `mov eax,[eax+0xc]` | `number` |
| `0x1202aca1` | `cmp eax,-1; je 0x1202acb9` | sentinel `number==-1` → **skip** |
| `0x1202acb2` | `mov eax,[eax+0x8]` | `flags` (MDSC flags) |
| `0x1202acb5` | `test al,0x1; jne 0x1202acc8` | **`flags&1`** — иначе skip |
| `0x1202ace1` | `push [eax+0xc]` | `%d` = `number` (не loop-index) |
| `0x1202aceb` | `push 0x12124bb4` | `levels\pack\%s\bitmaps\masks\alt\mask_%d` |
| `0x1202ad2e` | `add ecx,[esi+0x114]` (`number*0xC8`) | dest = `alt_array[number]` |
| `0x1202ad3c` | `call 0x12015c04` | CSX-load в dest (`0xffffff`, flag `1`) |
| `0x1202ad41` | `test eax,eax; je skip` | успех → без лога |
| `0x1202ad50` | `push 0x12124be0` | при ошибке: `AltMask File not found '%s'` |

Замечания:
- Alt-массив индексируется **по `number`** (`desc+0xc`), а не по loop-index;
  при `number == index` (retail-корпус) совпадает с primary-раскладкой.
- При `flags&1` но отсутствующем файле слот остаётся неинициализированным
  (load вернул ошибку); в корпусе таких нет — **110/110 alt-файлов существуют**.
- Ошибки загрузки не фатальны (лог + слот пуст) — совпадает по политике с
  primary (`Mask File not found '%s'`, `0x12124b98`).

## 4. Где alt читается в рендере — обычный геймплей или debug?

### 4.1 Читатель alt — `FUN_1202f17c` (A8 per-subcell mask draw)

`FUN_1202f17c` (`RVA 0x2f17c`, size 1592) — та же функция, что в A8/D-037
рисует обычные per-subcell маски. Для каждого из 4 subcell:

```
0x1202f314  mov  eax,[ecx+8*edx]          ; flags[sub] (dword)
0x1202f317  test eax,0x40000000          ; ALT bit
...
0x1202f348  add  ecx,[edx+0x114]          ; ALT array base  (bit set)
0x1202f380  add  ecx,[edx+0x110]          ; PRIMARY base    (bit clear)
            (ecx += number*200, number = [desc+0xc])
```

Т.е. **alt-маска выбирается по биту `0x40000000` в runtime-флаге subcell**, а не
по cvar. Это `dword`-флаг subcell (`cell+0x28`, flags 4×u32 `+0x00..0x0C`; mask-id
4×i32 `+0x10..0x1C`), см. decomp `FUN_1202f17c` строки ~36755-36763.

### 4.2 Кто ставит/снимает бит `0x40000000` — дверное состояние

`FUN_1202b4b0` (`RVA 0x2b4b0`, size 341) по cell-group id (`vtable+0x30`), для
каждого subcell с `mask_id != -1` и `desc.flags&1`, ставит/снимает бит:

```
0x1202b54e  mov edx,[eax+8]; test dl,1; je skip   ; desc.flags&1
0x1202b572  or  [ecx+2*edi],0x40000000            ; param2 != 0 -> SET
0x1202b58a  or  [ecx+2*edi],0x40000000            ; param2 == 0 -> clear:
0x1202b597  xor [eax+2*edi],0x40000000            ;   OR then XOR = clear
```

(`2*edi` при `edi=2*sub` = flags[sub] смещение `4*sub`.)

Вызывается из `FUN_12038d38` (`RVA 0x38d38`) как
`FUN_1202b4b0(this=DAT_121103e0, id=[obj+0x194], enable)`, где `enable` зависит
от состояния объекта (`[obj+0x3e0]`). Этот объект — дву­состояйный класс,
который в конструкторе `0x12039410` грузит `door_open.ssh`/`door_close.ssh`
(строки `0x12125d20`/`0x12125d30`, globals `DAT_1211094c`/`DAT_12110948`), а в
update `0x12039190` сравнивает состояние и вызывает `FUN_12038d38`
(`0x120391e7`; init/ctor — `0x12039164`). Установка/снятие alt-бита происходит
именно при **open/close** (двери): в `0x12038d38` open (`arg!=0`) пушит `param2=0`
(clear, `0x12038d4a`) → **primary**, close (`arg==0`) пушит `param2=1` (set,
`0x12038d68`) → **alt**. Т.е. бит `0x40000000` = состояние **closed**. Идентификация
класса как «дверного»
подтверждена строками `.ssh` и вызовами `FUN_12038d38`, но точное имя класса
RTTI не извлекалось (см. Concerns).

### 4.3 Путь вызова — игровой render loop, не debug

```
FUN_1202e148 (dispatch by [entity+0x14] & 0x3e)
  0x1202e174 and edx,0x3e; 0x1202e177 cmp edx,0x2; jne  -> type 2:
      push 1; add ecx,0x3c8; call FUN_1202c8ac(mode 1)  (0x1202e187)
  0x1202e194 cmp edx,0x8; jne                          -> type 8:
      add ecx,0x188; call FUN_1202dd6c                   (0x1202e1a2)
FUN_1202e094 (per-frame pass) -> FUN_1202c8ac(mode 2)
FUN_1202dd6c -> FUN_1202c8ac для двух mask-элементов объекта (+4/+8,
  0x1202de0d/6d) -> FUN_1202f17c (alt/primary)
```

Тип-тест подтверждён дизассемблером: `type 2` -> `0x1202e177..0x1202e187`
(`cmp edx,0x2` -> `FUN_1202c8ac`), `type 8` -> `0x1202e194..0x1202e1a2`
(`cmp edx,0x8` -> `FUN_1202dd6c`).

`FUN_1202c8ac` (`RVA 0x2c8ac`, callers=7: `0x12028835`/`88c8`/`8951`,
`0x1202de0d`/`6d`, `0x1202e0cf`, `0x1202e187`) вызывает `ApplyCellMask 0x1202bc54` и
затем `FUN_1202f17c`; это штатный per-entity/per-frame рендер масок, а не
консольный просмотр.

Cvar-режимы (`registration 0x12002400..0x12002490`; defaults 0):
`r_masks_show=0x12106bfc`, `r_masks_mode=0x12106bf8`, `r_masked_show=0x12106bec`.

| Cvar | Читается в Client? | Влияние на alt |
|---|---|---|
| `r_masks_mode` (`0x12106bf8`) | да (`[obj+0x8c]`) в `FUN_1202f17c` (`0x1202f17c`) и `0x1202cf9a`; прочие читатели (`0x12083xxx`) — `unverified (cvar readers not isolated)` | только косметика: `mode==1` — шахматный пропуск пикселей в `FUN_1202f17c` (`0x1202f17c`: `if ([cvar+0x8c]==1) if ((x^y)&1) ...`); `mode==2` — заливка `0xFFFFFFFF` в debug-композиторе `0x1202cf9a`. **На выбор alt/primary не влияет.** |
| `r_masks_show` (`0x12106bfc`) | **нет** (только запись при регистрации `0x12002430`) | иррелевантен |
| `r_masked_show` (`0x12106bec`) | **нет** (только запись `0x1200246f`) | иррелевантен |

**Вердикт §4:** alt-маска используется в штатном игровом рендере (A8 per-cell),
переключается runtime-битом `0x40000000`, который ставится/снимается при
open/close дву­состояйного (дверного) объекта. Не debug/console-only.

## 5. Triggers — Client или host/editor/P4?

| Факт | Evidence |
|---|---|
| Путь `levels\pack\%s\bitmaps\triggers\trigger_%d` | **только** `GoldenLand.exe` file `0x51a80` (VA `0x484a80`); в `Client.dll` строки нет |
| Host-загрузчик trigger-CSX | `GoldenLand.exe` `0x425fac` (`RVA 0x25fac`): `sprintf(buf, 0x484a80, pack=[obj+0x108], i)` + CSX-load `0x406ca8` в массив `[obj+0x3d564]`, count `[obj+0x3d568]`; вызов из host level loader `0x4276ab` (внутри `0x426807..`) |
| Host getter коллекции | `0x427fc0: mov eax,[ecx+0x3d564]` |
| Client `trigger_*.csx` | нет пути/загрузчика (строки отсутствуют) |
| Client `EF_TRIGGER` | только имя типа `0x121333c8` (enum name, `FUN_...` возвращает строку); sprite-пути нет |
| Client `r_triggers_show` (`0x12106bf4`) / `d_triggers` (`0x12106a1c`) | только запись при регистрации (`0x12002502` / `0x12002f81`); **чтений нет** |
| Host `r_triggers_show` (`global 0x469d10`) / `d_triggers` (`0x469b38`) | только запись при регистрации (`0x41c542` / `0x41cfc1`); **чтений нет** |
| Client `trigger_glow_map.bmp` | `0x12125fac`, грузится `FUN_12027360` (`0x12027360`) — generic glow в preview/minimap-функции (вместе с `persons_glow`), не per-trigger sprite |

**Вердикт §5:** `trigger_*.csx` **не** грузятся/не рисуются `Client.dll`;
загрузка — host-side level loader (`GoldenLand.exe`), а cvar-флаги
`r_triggers_show`/`d_triggers` в обоих бинарниках инертны (нет чтений). Для порта
это **не P1 Client-render**: trigger-спрайты = host/editor/debug-residual
(P4/editor, ср. D-036 EF_TRIGGER не реализован). Триггерная *логика* —
`Server.dll` (`bOpenTrigger`, SEF `triggers:`), отдельно от спрайтов.
Host game-vs-editor consumer статически не доказан (см. Concerns).

## 6. Сравнение с портом (что отсутствует)

- `assets`: `parse_masks` (`lvl.cpp:57-62`) читает первый u32 как `padding`;
  `LvlMask` (`lvl.hpp:26-28`) **не хранит `flags`** → условие `flags&1` теряется.
- `level_loader.cpp:152-174`: грузит только `bitmaps/masks/mask_<number>.csx`
  (primary); alt (`bitmaps/masks/alt/mask_*.csx`) не грузится.
- `mask_cells` flags (`level_loader.cpp:119-127`) = `relief | sound<<16`; бита
  `0x40000000` (alt-active) нет.
- `draw_rect_masks`/`select_row_mask_ids` (`mask_selection.cpp`,
  `level_screen.cpp:837-...`) выбирают только primary; alt не рассматривается.
- `door_runtime.cpp`/`LevelDoor` (`level.hpp:35-40`) меняют только walkable,
  без per-cell alt-бита/alt-ресурса.

## 7. Outcome

**A. Alt-маски используются в игровом рендере** (не только debug) — **Outcome A
подтверждён (закрытие 2026-12-14)**. Alt = дверь **закрыта** (runtime-бит
`0x40000000` выставлен → массив `[+0x114]`), primary = **открыта** (бит снят →
`[+0x110]`). На момент research P1-12 оставался `partial`: реализация
alt-рендера в порту ещё не сделана → заведена backlog-задача **`P1-12a alt-mask
render`**, позже реализована (см. «Implemented 2026-12-14 (D-143)»). Trigger-спрайты —
не P1 (host/editor/P4 residual).

### Точный scope будущей задачи (если A)

1. **Data:** сохранить `flags` в `LvlMask` (не отбрасывать первый u32).
2. **Load:** для `flags&1` грузить `bitmaps/masks/alt/mask_<number>.csx` в
   отдельный per-number store (`alt_masks`); missing/parse-error → warn+skip
   (как оригинал: лог `AltMask File not found`, слот пуст); sentinel `number==-1`
   пропускать.
3. **Runtime alt-бит:** хранить per-subcell бит `0x40000000` (отдельно от
   `relief/sound`, не переиспользовать биты 16..31). При `set_door_state`/
   open-close для cell-group двери: для каждого subcell с `mask_id != -1` и
   `desc.flags&1` снимать (open) / ставить (close) бит. Учесть маппинг
   cell-group tile-координат → mask-cell (`/2`, chunk-grid) по A8.
4. **Render:** в per-subcell mask draw при установленном бите брать
   `alt_masks[number]` вместо primary `masks[number]`; число/позиция/размер — из
   mask-описания (`number`, `x`, `y`), как сейчас.
5. **Tests (TDD):** (a) flags sweep pin: 175/175, 5036 entries, 110 `flags&1`,
   34 sentinel, 157 alt-файлов, 110/110 exists; (b) alt load на уровне с дверью
   и `flags&1`-маской; (c) door open→primary / close→alt (сверка выбранной
   текстуры); (d) `flags&1==0` → primary всегда.
6. **Регресс:** A8/D-037 primary-mask путь без изменений при бит=0.

Зависимость/пересечение: door-state runtime (`door_runtime`, P6a11) —
нужен сигнал open/close к маскам; A8 mask grid (`0x40000000` — новый бит).

### Implemented 2026-12-14 (D-143)

Alt-mask render реализован в порту. Правило совпадает с оригиналом: **дверь
закрыта → alt-маска, дверь открыта → primary** (`FUN_1202f17c` runtime-бит
`0x40000000`). Клетки cell-group двери отображаются в mask-chunk-grid делением
tile-координат на `/2`.

- **Load:** `LvlMask.flags` (`lvl.cpp`), `LevelMask.flags`/`alt_image`
  (`level_loader.cpp`); при `BLK_MDSC flags&1` грузится
  `bitmaps/masks/alt/mask_<number>.csx` (missing/parse-error → warn+skip,
  primary остаётся).
- **Runtime:** `MaskCellGrid.alt` пересобирается `rebuild_door_masks(doors,
  grid)` (`door_runtime.cpp`): для каждой закрытой двери (`state==0`) клетки
  cell-group `tile/2` → alt=1; вызов при загрузке (spawn) и в
  `LevelScreen::set_door_state`.
- **Selection/draw:** `CellMaskSelection.alt[4]` (`mask_selection.cpp`);
  `level_screen.cpp` собирает alt foreground-текстуру и рисует её, если клетка
  alt и alt есть, иначе primary. Alt хранится отдельным массивом, бит
  `0x40000000` не пишется в `relief|sound<<16`.
- **Tests:** `gl_assets` 295/295, `gl_game` 571/571, real `l6_2_2`
  flagged=7 alt + closed-door cells, `glview_screenshot` 11/11; full `ctest`
  23/23 (2382.06 s, 2026-12-14).
- **Статус:** P1-12 → `verified`; live P0–P1 tally **20 verified / 10 partial /
  1 unverified / 0 contradicted / 1 superseded (32)** (D-143; было D-141
  19/11/1/0/1).
- **Residual:** save-restored door state (P2, если ещё не восстановлен — alt
  после загрузки save отражает spawn-состояние); trigger-спрайты → P4
  EF_TRIGGER; manual visual gate OPEN (пользователь). Approximation: порт
  ставит alt на уровне **chunk** (door tile `cell/2` → вся mask-ячейка),
  оригинал — per-subcell; эквивалентно для текущего cell-level mask draw/A8,
  over-mark только если cell-group двери покрывает часть chunk.

## 8. Команды проверки (выполнено)

```powershell
$tools="I:\goldenland2dec\.local\toolchains"
$env:PATH="$tools\llvm-mingw-20261006-ucrt-x86_64\bin;$tools\ninja;$tools\cmake\cmake-4.4.4-windows-x86_64\bin;$env:PATH"
$gd="I:\Games\Златогорье-2"
$od="$tools\llvm-mingw-20261006-ucrt-x86_64\bin\llvm-objdump.exe"
$st="$tools\llvm-mingw-20261006-ucrt-x86_64\bin\llvm-strings.exe"
Get-FileHash "$gd\Client.dll" -Algorithm SHA256
& $od -p "$gd\Client.dll" | Select-String ImageBase
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x1202aa00 --stop-address=0x1202ada0 "$gd\Client.dll"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x1202b4b0 --stop-address=0x1202b5aa "$gd\Client.dll"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x1202f17c --stop-address=0x1202f3a0 "$gd\Client.dll"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x12038d38 --stop-address=0x12038d94 "$gd\Client.dll"
& $st -t x "$gd\Client.dll" 2>$null | Select-String -Pattern "triggers|trigger_|EF_TRIGGER|alt|mask"
& $st -t x "$gd\GoldenLand.exe" 2>$null | Select-String -Pattern "triggers|trigger"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x425fac --stop-address=0x4260e0 "$gd\GoldenLand.exe"
# temp harness (вне repo, не коммитится): GameVfs sweep BLK_MDSC
clang++ --target=x86_64-w64-mingw32 -std=c++20 -O2 -DMINIZ_STATIC_DEFINE `
  -I I:\goldenland2dec\src\assets\include -I I:\goldenland2dec\third_party\miniz `
  -I I:\goldenland2dec\build\third_party\miniz "$env:TEMP\opencode\p1-12\flags_sweep.cpp" `
  I:\goldenland2dec\build\libgl_assets.a I:\goldenland2dec\build\third_party\miniz\libminiz.a `
  -o "$env:TEMP\opencode\p1-12\flags_sweep.exe"
& "$env:TEMP\opencode\p1-12\flags_sweep.exe" $gd
```

## 9. Files changed / commit / encoding

- Создан `docs/research/p1-12-alt-masks-triggers.md` (этот файл).
- Production-код/тесты не менялись.
- Временный harness — вне репозитория (`%TEMP%\opencode\p1-12\`), не коммитится.
- Кодировка UTF-8 без BOM, `nul=0`.
- Commit: `docs: research P1-12 alt masks and trigger sprites` (hash см. `git log -1`).

## 10. Unverified / concerns

- **Класс-дверь:** open/close-тоггл alt-бита привязан к классу, грузящему
  `door_open.ssh`/`door_close.ssh` и вызывающему `FUN_12038d38`; RTTI-имя класса
  и полная иерархия (0x12125b10 vs 0x12125d08) статически не извлечены. Дверная
  природа — сильная, но не 100% RTTI-подтверждённая.
- **Host trigger render:** trigger-CSX грузятся host level loader'ом
  (`0x425fac`), но `r_triggers_show`/`d_triggers` не читаются ни в Client, ни в
  host (прямой global). Рисует ли host их в геймплейном режиме (и при каких
  условиях) — **unverified**; для Client render это нерелевантно (путь/чтений нет).
- **MDSC→container mapping:** `desc+0x8 = flags` и `desc+0xc = number`
  установлено из Client-загрузчика; перестановка `(x,y,flags,number)` относительно
  файлового `(flags,number,x,y)` — inferred (совпадает с audit), отдельный хост-парсер
  MDSC в этой задаче не трассирован.
- **Alt при missing file:** слот остаётся неинициализированным; на retail
  110/110 файлов есть, поэтому поведение пустого слота не наблюдалось.
- **`flags==0x3`** (1 entry): bit0 (alt) и bit1 — семантика bit1 не исследована
  (в alt-загрузчике/выборе участвует только bit0).
