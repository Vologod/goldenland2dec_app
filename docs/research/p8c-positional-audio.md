# P8c — Positional / 3D ambient: research по оригиналу

Дата: 2026-12-09. Задача: Task 1 плана P8c (research, без кода).
Спека: `docs/specs/2026-12-09-p8c-positional-audio-design.md` (§4, §7).
Продолжение P8a/P8b. Источник истины — `Client.dll` (дизассемблер/декомпилят)
и `dare.dll`; при отсутствии статического вывода помечено **unverified**.

## 0. Файлы, хэши, инструменты

| Файл | SHA-256 | ImageBase | Роль |
|---|---|---|---|
| `Client.dll` | `FBF213B4B820E767A529556D0F7E4D29EE2202E7E39C3E49043F49D55DAB5C16` | `0x12000000` | клиентский позиционный эмбиент |
| `dare.dll` | `5060B2A671619744E09B3B1FEA9354BE023A89D8759F5083DF3BDAA20D2D9A31` | `0x10000000` | 3D-аудио (DirectSound/EAX), импортируется как `Dare.dll` |

- Декомпилят: `.local/decomp/client/decompiled.c` (RVA в шапке `/* rva=... size=... */`).
- Дизассемблер: `llvm-objdump -d --x86-asm-syntax=intel --no-show-raw-insn`.
- `.data`/`.data1` читались парсингом PE (RVA→файловый offset).
- `Client.dll` PE: `.text` VA `0x12001000`, `.data` VA `0x120f8000`,
  `.data1` VA `0x12122000`, `.data1` VSize `0x1331c`.

Все VA в документе = VA из `Client.dll`; `RVA = VA − 0x12000000`.
`DAT_xxx` в декомпиляте Ghidra — это адрес глобала (VA).

### 0.1 Импорт DARE (значимые функции)

`_DARE_Set3DPosition@16`, `_DARE_Set3DFactors@12`, `_DARE_Apply3D@0`,
`_DARE_ChannelSet3DPosition@16`, `_DARE_ChannelSet3DAttributes@28`,
`_DARE_ChannelSetAttributes@16`, `_DARE_ChannelSetEAXMix@8`,
`_DARE_SamplePlay3DEx@32`, `_DARE_SamplePlayEx@24`,
`_DARE_SampleSetVAMParams@12`, `_DARE_StreamPlay@16`,
`_DARE_StreamCreateFile@20`, `_DARE_MusicHandleEvents@0`, `_DARE_Get3DPosition@16`.
(Вывод: `llvm-objdump -p Client.dll`, секция Import Tables.)

## 1. Listener: обновление каждый кадр

Цепочка вызовов (VA):

- Пер-кадровый вход: `FUN_1203cddc` (RVA `0x3cddc`, VA `0x1203cddc`; caller —
  `decompiled.c:46896`, в кадровом апдейте).
  - `FUN_1202e3c0(&DAT_12111360, &local_8)` (RVA `0x2e3c0`; сигнатура
    `(this, int out[2])`, `out[0]`→`local_8`, `out[1]`→`local_4`) —
    получает **центр камеры в клетках карты**:
    - `x = ((*(this+0x95c4) >> 1) + *(this+0x9590)) / 0x18` (делитель 24),
    - `y = ((*(this+0x95c8) >> 1) + *(this+0x9594)) / 0x12` (делитель 18).
    Т.е. listener `x,y` — **мировые клетки (тайлы)**, не пиксели
    (пиксельный скролл камеры делится на размер клетки 24×18).
  - `FUN_120bdb84(DAT_12110f14, x, y)` (RVA `0xbdb84`), затем `FUN_120c1390()`
    (= `DARE_Apply3D`).
- `FUN_120bdb84` (VA `0x120bdb84`): если `param_1!=0` — `this+0x38 = x`,
  `this+0x3c = y`, вызов `FUN_120bcd1c(this)` (RVA `0xbcd1c`); если
  `*(this+0x70)!=0` — `FUN_120bc5a4(this)` (RVA `0xbc5a4`, покадровый апдейт).
  `DAT_12110f14` — экземпляр менеджера (см. §3).

`FUN_120bcd1c` (VA `0x120bcd1c`, size 783) — обновление слушателя/громкостей:

1. Берёт режим камеры `iVar9 = *(param_1+0x34)` и выставляет ориентацию:
   - режим `0/1` (`-1<iVar9<2`): `+0x4c=1.5f` (listener z),
     вектор A `+0x50/+0x54/+0x58 = (0, −1, 0)`, вектор B `+0x5c/+0x60/+0x64
     = (0, 0, 1)`; `+0x44=+0x48=0`; `DARE_Set3DFactors(-1,1,1)`.
   - режим `2`: `+0x4c = *(param_1+0x40)` (listener z, дефолт `30.0f`),
     A `(0,0,−1)`, B `(0,−1,0)`; `+0x44=+0x48=0`; `Set3DFactors(-1,1,1)`.
2. Всегда: `float(+0x44) = (float)(int +0x38)`, `float(+0x48) = (float)(int
   +0x3c)` — координаты камеры в клетках; `+0x4c` — z из пресета.
3. `FUN_120c13c4(param_1+0x44, 0, param_1+0x50, param_1+0x5c)` (RVA `0xc13c4`)
   = `DARE_Set3DPosition@16(pos, 0, orientA, orientB)` + `DARE_Apply3D@0`.
4. Если `*(param_1+0x70)!=0` — проходит по источникам и обновляет громкость
   (формула §5). `+0x70` = «мир/слушатель активен».

**Единицы:** мировые клетки (тайлы); z тоже в клетках. Для `l1_1` (z источника
= 0, `radius = 5`) слышимость возможна только при listener z ≈ 1.5 (режимы 0/1);
режим 2 (`z=30`) дал бы `dist² ≥ 900 ≫ radius²=25` и всё замьютил, поэтому
изо-камера `l1_1` использует режим 0/1. Точная запись `+0x34` (какой режим
выставляет игра) статически **не найдена — unverified** (см. §9).

**Ориентация фиксирована** для изо-вида: A=(0,−1,0), B=(0,0,1)
(из декомпилята `decompiled.c:123253-123260`). Панорама в оригинале
считается **внутри DARE**, а не в клиенте (см. §6), поэтому «right»-вектор
слушателя получается из A×B.

`Set3DFactors(-1, 1, 1)` (`_DARE_Set3DFactors@12`): три float —
`−1.0`, `1.0`, `1.0` (`decompiled.c:123264,123279`; константы `0xbf800000`,
`0x3f800000`). Семантика `−1` (вероятно «дистанционный фактор = дефолт»)
и точный порядок аргументов в dare.dll — **unverified**; факт передачи —
verified.

## 2. In-memory запись источника (stride `0x3c`)

Массив: `base = *(manager+0x04)`, `count = *(manager+0x08)`; stride `0x3c`.
Поля выведены из `FUN_120bc5a4`, `FUN_120bcd1c`, `FUN_120bd02c`,
`FUN_120be598` (деструктор), `FUN_120bd680`.

| Смещ. | Тип | Индекс dword | Роль | Доказательство |
|---|---|---|---|---|
| `+0x00` | int | 0 | handle сэмпла/стрима | `FUN_120bf800(…,*rec)`, `FUN_120be598:124044` |
| `+0x04` | uint | 1 | время следующего запуска (ms, `timeGetTime`) | `bc5a4:122977,123151`; `bd02c:123405,123458,123475` |
| `+0x08` | char* | 2 | heap-буфер пути к файлу | `FUN_120be598:124037-124040` (free vtable+8) |
| `+0x0c` | float | 3 | source x (клетки) | `bc5a4:123072-123074`; `bcd1c:123302-123304` |
| `+0x10` | float | 4 | source y (клетки) | там же |
| `+0x14` | float | 5 | source z (клетки) | там же; `bd02c:123460-12347c` |
| `+0x18` | float | 6 | радиус случайного смещения позиции (флаг `0x4`) | `bd02c:123521-123531` (`…*rand*rec[+0x18]`) |
| `+0x1c` | int | 7 | EAX-mix (float как int) | `bd02c:123552` → `DARE_ChannelSetEAXMix(handle,rec[+0x1c])` |
| `+0x20` | float | 8 | доля громкости (0..1; `<=0` ⇒ «полная») | `bcd1c:123323`; `bc5a4:123061-123069` |
| `+0x24` | float | 9 | min distance (DARE `ChannelSet3DAttributes` arg3) | `bd02c:123541,123556` |
| `+0x28` | float | 0xa | max distance = **радиус** (arg4; гейт) | `bcd1c:123301,123305`; `bc5a4:123071,123075`; `bd02c:123547` |
| `+0x2c` | int | 0xb | базовый интервал (мин) | `bd02c:123403,123475` |
| `+0x30` | int | 0xc | интервал max (для случайного интервала) | `bd02c:123463,123466` |
| `+0x34` | uint | 0xd | флаги (см. ниже) | `bc5a4:123052`; `bcd1c:123299`; `bd02c:123480` |
| `+0x38` | int | 0xe | id группы/приоритета | `bc5a4:123102`; `bd02c:123427` |

Флаги `+0x34` (биты, verified по использованию):

- `0x1` — **«только ночь»** (night-only); `0x2` — **«только день»**
  (day-only). Гейт — сравнение на **точное равенство** `f==1.0` (день)/
  `f==0.0` (ночь): запись с битом `0x1` отбрасывается при `f==1.0`, с
  битом `0x2` — при `f==0.0` (`bc5a4:123186-123189`). Множитель в `bcd1c`:
  `0x1`→`1−daynight`, `0x2`→`daynight` (`bcd1c:123317-123322`).
- `0x4` — случайное смещение позиции по кругу (`bd02c:123521`).
- `0x8` — случайный интервал между `+0x2c` и `+0x30` (`bd02c:123462`).
- `0x10` — «это стрим» (в деструкторе free через `DARE_Stream*`, иначе
  стоп сэмпла) — вывод из `FUN_120be598:124046-124053` (**inferred**).
- `0x40` — **не-позиционный (2D)** запуск: ветка `bd02c:123511-123514`
  играет без позиции и `return` (3D-путь пропускается). В `bcd1c` при
  `flags&0x40` дистанционный гейт/громкость не трогаются (`bcd1c:123300`).
- `0x80` — loop (передаётся как последний аргумент `FUN_120bf928`;
  `bd02c:123512-123543`; «loop+день/ночь» → кроссфейд `bc5a4:123053`).
- `0x100` — выбор моно/3D-VAM: `FUN_120bf27c(handle, 0|2, 0)` (`bd02c:123535`).

## 3. `BLK_SENV` 48-байтная запись — что в данных `l1_1`

Менеджер описан §2; `DAT_12110f14` создаётся `FUN_120be6c4` (RVA `0xbe6c4`,
размер объекта `0x88`). `+0x04` (array) и `+0x08` (count) в конструкторе
нулевые, заполняются позже (см. §4 — заполняет **host**).

`BLK_SENV` в `l1_1.lvl` (распакован `glpak` из `levels.pak`): блок по
offset `0x4BFC7`, payload `436` байт; 16-байтовый заголовок (`FF..`,
`float(-1)×3`), `u32 count`, 3 строки (`u32 len`+bytes, cp1251), затем
`count` записей «строка + 48 B». Разобрано вручную; `436/436` байт.
Порядок 48 B: `float x,y,z,radius,vol_a,vol_b,field6,field7; u32 a,b,c,d`.

Все 4 записи `l1_1` (verified чтением payload):

| # | path | x | y | z | radius | vol_a | vol_b | field6 | field7 | a | b | c | d |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 0 | `sounds\locations\mech.wav` | 7 | 13 | 0 | 5 | 1.0 | 1.0 | 4.1 | 63.8 | 25 | 40 | 128 (0x80) | 0 |
| 1 | `sounds\locations\bulk.wav` | 26 | 53 | 0 | 5 | 1.0 | 0.70 | 3.9 | 60.5 | 14 | 43 | 8 (0x8) | 0 |
| 2 | `sounds\locations\bulk.wav` | 29 | 69 | 0 | 5 | 1.0 | 0.76 | 3.7 | 52.9 | 14 | 31 | 8 (0x8) | 0 |
| 3 | `sounds\locations\bulk.wav` | 86 | 49 | 0 | 5 | 1.0 | 0.70 | 3.4 | 50.4 | 12 | 31 | 8 (0x8) | 0 |

Наблюдения по данным:
- `x,y` — целые, `z=0`, `radius=5` — согласуется с мировыми **клетками** (§1).
- `vol_a=1.0` у всех; `vol_b<1` у `bulk` — вероятно дневная/ночная громкость
  (день громче), но строго **не доказано** (host-side, §4).
- `a<b` у всех; `c` = `0x80` (mech) или `0x8` (bulk) — идеально совпадает с
  битами loop/random-interval record-флагов (§2).

## 4. Как записи `0x3c` заполняются из `BLK_SENV` — **unverified (host-side)**

Доказанный факт: заполнение делает **host** (`GoldenLand.exe`), а не
`Client.dll`:

- Единственный экспорт `Client.dll` — `GetClientAPI` (`Ordinal 1`,
  RVA `0xca88c`). Он возвращает host'у таблицу `param_2[]`, среди которых
  `param_2[9] = DAT_12110f14` — **прямой указатель на менеджер**
  (`decompiled.c:132013,132017`), и `param_2[8] = DAT_12110f18` — аудио-система.
- В `decompiled.c` **нет** функции, которая писала бы поля record'ов
  `+0x0c…+0x38`/массив `+0x04`/`count +0x08`: массив трогают только
  покадровые апдейты (`bc5a4`,`bcd1c`,`bd02c`), деструктор (`be598`) и
  конструктор (`be6c4`). (Проверено grep по `0x3c`-циклам и по записям
  `+0x28/+0x2c/+0x30`; см. §10.)
- Блок `BLK_SENV` парсит только `GoldenLand.exe` (P8b research §5/§9;
  в `Client.dll`/`Server.dll` строк `SENV/ambience/dayloop` нет).

⇒ Точный маппинг 48 B → `0x3c` живёт в `GoldenLand.exe` (декомпилята нет).
Ниже — **гипотеза (НЕ источник истины)**, согласованная со значениями `l1_1`
и с семантикой полей из §2; требует подтверждения live-оракулом (§9).

| BLK_SENV | → record (кандидат) | Обоснование |
|---|---|---|
| `x,y,z` | `+0x0c,+0x10,+0x14` | точная семантика позиции, единицы совпадают |
| `radius` | `+0x28` (maxDist/гейт) | единственный «радиус»; значения `5` |
| `vol_a` (1.0) | `+0x20` (доля громкости) | 1.0 = полная; `+0x20` — единственная доля |
| `vol_b` | `+0x24`? **или** отдельная day/night-запись | `vol_b<1`; но `+0x24` клиент трактует как minDist → противоречие ⇒ unverified |
| `field6,field7` | `+0x18`/`+0x1c` или `+0x24` — **не установлено** | значения 3.4…63.8 не ложатся однозначно |
| `a` (25/14/14/12) | `+0x2c` (interval min) | `a<b`; планировщик ждёт `+0x2c < +0x30` при флаге `0x8` |
| `b` (40/43/31/31) | `+0x30` (interval max) | то же |
| `c` (0x80/0x8) | `+0x34` (флаги) | `0x80`=loop, `0x8`=random-interval — совпадает с битами клиента |
| `d` (0) | `+0x38` (group/приоритет) | 0 = без группы |

Пункты `x,y,z→позиция`, `radius→+0x28`, `a→+0x2c`, `b→+0x30`, `c→+0x34`,
`d→+0x38` — **сильная корреляция** (значения + семантика), но всё это
host-side и формально **unverified**. `vol_a/vol_b/field6/field7` — тем более
**unverified**.

## 5. Активация / затухание / громкость (в клиенте)

**Дистанционный гейт (verified, дизассемблер `0x120bd460…0x120bd48c`):**
`radius = rec[+0x28]`, `d² = (sx−lx)²+(sy−ly)²+(sz−lz)²` относительно
listener `+0x44/+0x48/+0x4c`. Если `d² > radius²` — громкость `0`
(сравнение `fcompp`/`jbe`). Т.е. слышно при `d² <= radius²`
(на границе `==` ещё слышно). Спека §7 пишет `dist² < radius²` — отличие
только в точке равенства (minor, см. §8).

**Громкость, `FUN_120bcd1c` (при смене listener), verified:**
```
cfg = *(int*)(DAT_12106b08 + 0x8c)         // рантайм-конфиг (0..100), 0 в образе
vol = rec[+0x20]
if (flags & 0x40): return                   // 2D: без 3D-громкости
if (radius² < d²): SetAttrs(handle, vol=0)
else if ((flags&0x80)==0 || (flags&3)==0):  // не loop ИЛИ без день/ночь
    g = ROUND(cfg * vol)
else:                                        // loop И (день или ночь)
    g = (vol <= 0) ? 100 : ROUND(100 * vol)
    f = 1.0; if (flags&1) f = 1.0 - daynight; if (flags&2) f = daynight
    if (f < 1.0) g = ROUND(g * f)
    if (active) SetAttrs(handle, g)
```
(`decompiled.c:123299-123340`; константы `de8=0.0`, `dd8=100.0`, `de0=1.0`.)

**Громкость, `FUN_120bc5a4` (каждый кадр), verified:**
для записей `(flags&0x80)` c `(flags&3)!=0`:
```
f = 1.0; if (flags&1) f = 1.0 - daynight; if (flags&2) f = daynight
g = (vol<=0) ? cfg : ROUND(cfg * vol)
if (f < 1.0) g = ROUND(g * f)          // 0x1=night-only, 0x2=day-only
if (d² > radius²) g = 0
SetAttrs(handle, g)
```
(`decompiled.c:123053-123089`.)

`cfg` (`DAT_12106b08+0x8c`, в `bd680` — `DAT_12106b00+0x8c`) — рантайм-значение
конфига (в статическом образе `0`; инициализируется из `gv_sound_*`).
Вероятно `gv_sound_effect_vol` (default `100`, `Server.dll:2782`), но точная
привязка слота Client — **unverified**.

**Панорама/затухание кривой:** клиент **не** считает плавное затухание и
pan — он лишь ставит бинарный гейт по радиусу и передаёт DARE позицию,
min/max distance и listener-ориентацию. Кривая и pan — внутри `dare.dll`
(§6) ⇒ **unverified**; для порта действует provisional спеки §7.

## 6. DARE 3D: роли вызовов и модель

Verified по клиенту:
- Listener каждый кадр: `DARE_Set3DPosition@16(pos3, 0, orientA3, orientB3)`
  (`FUN_120c13c4`) + `DARE_Apply3D@0`.
- `DARE_Set3DFactors@12(-1.0, 1.0, 1.0)` при смене режима камеры
  (`FUN_120c13b0`).
- Запуск источника (через `FUN_120bf928`, RVA `0xbf928`):
  - **сэмпл 3D** → `DARE_SamplePlay3DEx@32(sample, pos*, …, vol, …, loop)`
    (позиция — указатель на 3 float; `bd02c` передаёт `&{x,y,z}`);
  - **стрим** → `DARE_StreamPlay@16(channel, 1, loop?4:0, vol)` затем
    `DARE_ChannelSet3DPosition@16(channel, pos…)` +
    `DARE_ChannelSetAttributes@16(channel, −1, vol, −101)` + `DARE_Apply3D`.
- `DARE_ChannelSet3DAttributes@28(channel, 0, minDist=+0x24, maxDist=+0x28,
  360, 360, 100)` (`FUN_120bf730`; `bd02c:123556`).
- `DARE_ChannelSetEAXMix@8(channel, rec[+0x1c])` (`FUN_120bf7c4`).
- `DARE_SampleSetVAMParams@12(sample, 0|2, 0)` (`FUN_120bf27c`, бит `0x100`).

**Модель затухания/пана DARE:** задаётся min/max distance (`+0x24/+0x28`),
`rolloff` из `Set3DFactors` (передаётся `1.0`) и ориентацией/позицией
listener. Конкретная кривая (linear/inverse/exponent) и pan-закон —
**внутри `dare.dll` (DirectSound3D/EAX), статически не извлечены —
unverified**. Семантика параметров `SamplePlay3DEx@32` (средние 3 арг) и
`sentinel −1/−101` — **unverified**.

**Единицы:** мир — клетки (тайлы) (§1); `DARE` получает те же числа.
`z`: listener `1.5` (режимы 0/1) или `30` (режим 2); источники `z=0`.
Экранных единиц в позиционном пути нет.

## 7. Интервалы / случайность / приоритет (verified арифметика)

`FUN_120bc5a4` (покадрово):
- `+0x78 = +0x74; now = timeGetTime(); +0x74 = now` (ms).
- Обновляет стримы музыки/эмбиента (`+0x1c/+0x20`, `+0x24/+0x28`,
  `+0x2c/+0x30`).
- Собирает **уникальные** id групп `+0x38` (включая `0`), затем для каждой
  группы: busy-ветка планирует **все** созревшие (`prev < next <= now`)
  участники, idle-ветка — не более одного случайного через `FUN_120bd02c`.
  Подробно: `docs/research/p8b10b-ambient-groups.md`.
- Отдельно: записи с `+0x38==0`, у которых `+0x04 <= now` и проходит
  день/ночь → `FUN_120bd02c`.
- Если что-то играло (`+0x7c`) → `DARE_Apply3D`.

`FUN_120bd02c` (RVA `0xbd02c`, size 1574) — запуск/планирование одного
источника:
- Если источник ещё не активен (`DARE_ChannelIsActive`==1 → пропуск):
  - `base = rec[+0x2c]`.
  - **День/ночь-кроссфейд интервала** — отдельный блок без проверки группы,
    срабатывает только при **строго** `0 < daynight < 1`
    (`decompiled.c:123406-123425`). Корректирует базовый интервал
    `base = rec[+0x2c]` в `adj`:
    - флаг `0x1` (night-only): `adj = base + ROUND((base + magic) *
      daynight * 4.0)` (`123411-123414`);
    - флаг `0x2` (day-only): `adj = adj + ROUND((adj + magic) *
      (1 − daynight) * 4.0)` (`123420-123424`).
    Для не-группового/не-случайного случая итог:
    `next = (base + ROUND((base + magic) * daynight * 4.0)) * 100 + now`
    (т.е. `adj*100 + now`), затем `return` (`123475`).
  - **Отсечка группы `60000 ms`** — отдельный блок: только при `+0x38!=0`
    И (`daynight==0` или `==1`) (`decompiled.c:123428`). Считает минимальный
    зазор `now − other[+0x04]` по той же группе; если он `> 60000 ms`:
    `next = now + ROUND((adj + magic) * 100.0 * rand01)` (`123450-123459`),
    `return`.
  - **Случайный интервал** (флаг `0x8` и `base < rec[+0x30]`):
    `next = adj*100 + now + ROUND((+0x30−base)*100 * rand01)`;
    `rand01 = _rand() * (1/32767)`; `return` без запуска.
  - иначе `next = adj*100 + now`; `return`.
- Иначе (созрел, `+0x04 >= prevTime`) — **запуск**:
  - день/ночь-гейт (`flags&1` и `daynight==1` и т.п.);
  - громкость (как §5);
  - `flags&0x40` → 2D-плей и `return`;
  - иначе 3D: при `flags&4` случайное смещение позиции на круге радиуса
    `rec[+0x18]`, угол `= rand01 * 2π` (константы `df0≈π`, `df8=2.0`);
    `DARE_SamplePlay3DEx`/`StreamPlay`; дистанционный гейт; EAX-mix;
    `ChannelSet3DAttributes(360°,360°,100)`; `+0x7c=1`.

Единицы `+0x2c/+0x30`: в планировщике умножаются на `100` и прибавляются к
`now` (ms), т.е. **1 единица ≈ 100 ms** (децисекунды). Для `l1_1`
`a,b` (25/40 и т.п.) дают интервалы ≈2.5–4.0 s — правдоподобно, но привязка
`a,b → +0x2c,+0x30` host-side (§4) ⇒ **интервал-семантика unverified**;
формула планировщика — verified.

**Приоритет/лимит каналов:** ограничение «один участник на id группы `+0x38`
за проход» + отсечка `60000 ms` внутри группы (verified). Общий лимит
одновременных каналов — внутри DARE/аудио-пула (`FUN_120bf928`), точное
число — **unverified**.

## 8. Константы `.data1` (verified чтением PE + operand-width дизассемблера)

VA (`ImageBase 0x12000000`), тип по ширине операнда:

| VA | как | значение | смысл/использование |
|---|---|---|---|
| `0x12131dc0` | double | `3.05185094759972e-05` = **1/32767** | нормализатор `_rand` (`bc5a4`) |
| `0x12131dc8` | float | `0.0` | «ночь» (`fcomp [dc8]`) |
| `0x12131dcc` | float | `1.0` | «день» |
| `0x12131dd0` | float[2] | `{0.0, 4294967296.0}` | int→float sign-magic |
| `0x12131dd8` | float | `100.0` | масштаб громкости 0..100 |
| `0x12131de0` | float | `1.0` | полный кроссфейд/дефолт |
| `0x12131de8` | float | `0.0` | порог «vol<=0» |
| `0x12131df0` | double | `≈π` (биты `0x400921FB54411744`, ≈3.14159265) | случайный угол позиции |
| `0x12131df8` | double | `2.0` | угол = `rand01 * 2π` |
| `0x12131e00` | double | `1/32767` | нормализатор `_rand` (`bd02c`) |
| `0x12131e08` | double | `100.0` | интервал `×100` |
| `0x12131e10` | float | `4.0` | масштаб интервала день/ночь-группы |
| `0x12131e14` | float | `0.0` | ноль |
| `0x12131e18` | float | `1.0` | единица |
| `0x12131e20` | float[2] | `{0.0, 4294967296.0}` | int→float sign-magic |

День/ночь: `day=1.0` (`dcc`), `night=0.0` (`dc8`); значение `fVar6` берётся
из `DAT_12110ef8->vtable+0xc()` каждый кадр, если объект есть, иначе `1.0`
(день) (`bc5a4:122980-122986`, `bcd1c:123289-123292`). Совпадает с P5c2b
(D-114): `+0x3c==1.0` день / `==0.0` ночь.

## 9. Unverified / открытые вопросы (и live-оракул)

1. **Маппинг 48 B `BLK_SENV` → `0x3c`** (какие из
   `vol_a/vol_b/field6/field7` идут в `+0x18/+0x1c/+0x20/+0x24`, и как
   `a,b,c,d`). Причина: заполняет host `GoldenLand.exe`; `Client.dll`
   лишь обновляет записи. Что проверено: экспорт `GetClientAPI`,
   отсутствие писателя массива в `decompiled.c`, парсинг `BLK` только в host.
   **Live-оракул:** запустить оригинал, загрузить `l1_1`; в отладчике взять
   `manager = *(0x12110f14)` (VA в `Client.dll`), массив
   `base = *(manager+0x04)`, `count = *(manager+0x08)`; снять `count×0x3c`
   байт и сопоставить с SENV-записями (`mech: 7,13,0,5,1.0,1.0,4.1,63.8,
   25,40,0x80,0`) — это даст точные `+0x18/+0x1c/+0x20/+0x24/+0x2c/+0x30/
   +0x34/+0x38`.
2. **Режим камеры `+0x34`** (0/1 vs 2) для изо-вида — не найдено место записи.
   Влияет на listener z/ориентацию. Live: прочитать `*(manager+0x34)` на
   `l1_1`; ожидается 0/1 (z=1.5), иначе звук в радиусе 5 был бы не слышен.
3. **Кривая затухания и pan-закон DARE** (`dare.dll`, DirectSound3D/EAX) —
   не извлечены. Provisional спеки §7: `att=clamp(1−dist/radius,0,1)`,
   equal-power pan `dx/radius`. При расхождении — правка spec/DECISIONS.
4. **Семантика `Set3DFactors(-1,1,1)`** (роль `−1`), аргументов
   `SamplePlay3DEx@32`, sentinel'ов `−1/−101` — не задокументированы в DARE.
5. **`cfg` (`DAT_12106b08+0x8c`)** — точный слот `gv_sound_*` не подтверждён
   (вероятно `gv_sound_effect_vol=100`).
6. **Цвет/лимит каналов** DARE (максимум одновременных 3D-голосов) — не
   извлечён; ограничение по группам `+0x38` подтверждено.

## 10. Прочие факты и команды проверки

- Менеджер `DAT_12110f14` создаётся `FUN_120be6c4` (RVA `0xbe6c4`):
  `+0x34 = 2` (режим по умолчанию), `+0x38/+0x3c = 0x11` (17),
  `+0x40 = 30.0f`, `+0x70 = 0`, `+0x74/+0x78 = timeGetTime`,
  `+0x20/+0x24 = 100` (громкости стримов).
- Деструктор/очистка: `FUN_120be598` (RVA `0xbe598`) — free пути `+0x08`,
  stop/free сэмпла/стрима по биту `0x10`.
- Покадровый вызов `FUN_1203cddc` — из `decompiled.c:46896`.

```powershell
$tools="I:\goldenland2dec\.local\toolchains"
$od="$tools\llvm-mingw-20261006-ucrt-x86_64\bin\llvm-objdump.exe"
Get-FileHash "I:\Games\Златогорье-2\Client.dll" -Algorithm SHA256
Get-FileHash "I:\Games\Златогорье-2\dare.dll"   -Algorithm SHA256
& $od -p "I:\Games\Златогорье-2\Client.dll"    # ImageBase 12000000, Dare.dll imports
& $od -d --x86-asm-syntax=intel --no-show-raw-insn `
  --start-address=0x120bd02c --stop-address=0x120bd652 "I:\Games\Златогорье-2\Client.dll"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn `
  --start-address=0x120bc5a4 --stop-address=0x120bccfb "I:\Games\Златогорье-2\Client.dll"
# BLK_SENV l1_1: распаковка и ручной разбор (offset 0x4BFC7, payload 436)
build\bin\glpak.exe extract "I:\Games\Златогорье-2" --file "levels/lvl/l1_1.lvl" --out <dir>
```

## 11. Расхождения с provisional спеки §7 (для DECISIONS/STATUS)

1. **Гейт:** оригинал — слышно при `d² <= radius²` (`jbe`, граница включена);
   спека §7 — `dist² < radius²`. Отличие лишь в точке равенства (minor).
2. **Затухание/pan:** клиент **не** считает плавную кривую/pan вообще — это
   DARE; спека-модель (`att=1−d/r`, equal-power) — **provisional** (без
   изменения, пока DARE не извлечён).
3. **День/ночь:** фактор — точное `1.0`(день)/`0.0`(ночь); в клиенте
   кроссфейд-множитель `(1−f)`/`f` применяется к **loop+day/night**
   записям. `vol_a/vol_b` как день/ночь-громкости — **гипотеза** (host),
   не подтверждена.
4. **Интервалы:** формула `next = now + field*100 (+rand)` (field ≈ 100 ms);
   привязка к `a,b` — host-side (unverified).
5. **Приоритет:** один участник на `+0x38`-группу за проход + отсечка 60 s.

6. **Громкость:** уточнено в P8c-followup (дизассемблер `0x120bd2bd`,
   `0x120bcf08`): клиент читает громкость из `+0x20` (`vol_b`), а `+0x1c`
   (`vol_a`) передаёт в `DARE_ChannelSetEAXMix`. Модель P8c «volume=vol_a»
   заменена; см. `docs/research/p8c-followup-ambient-scheduling.md`.

## Live oracle (2026-12-09, GoldenLand.exe PID 15780, Client.dll @0x12000000)

- DAT_12110f14 (RVA 0x110f14) -> manager ptr; +0x04 = records array ptr, +0x08 = count; stride x3c.
- Listener cells at manager +0x38/+0x3c (live: (91,78)).
- Live 0x3c record <-> BLK_SENV 48-byte record (confirmed on l1_1, 4 records):

| off | type | meaning |
|---|---|---|
| +0x00 | u32 | id (0xFFFF0000 | index+3) |
| +0x04 | u32 | timer/next ms (not SENV) |
| +0x08 | u32 | heap path pointer (not a timer; P8-B15) |
| +0x0C | f32 | x |
| +0x10 | f32 | y |
| +0x14 | f32 | z |
| +0x18 | f32 | radius = SENV field3 (l1_1 = 5) |
| +0x1C | f32 | vol_a = field4 |
| +0x20 | f32 | vol_b = field5 |
| +0x24 | f32 | field6 |
| +0x28 | f32 | field7 = outer/distance gate (l1_1 50.4..63.8) |
| +0x2C | u32 | a |
| +0x30 | u32 | b |
| +0x34 | u32 | c = flags (l1_1 0x80 / 0x8) |
| +0x38 | u32 | d |

- Exact match e.g. rec0: x=7,y=13,z=0,field3=5,vol_a=1,vol_b=1,field6=4.1,field7=63.8,a=25,b=40,c=0x80,d=0.
- Conclusion: **mapping now verified via live memory** (was host-side unverified); outer audibility distance = field7 (+0x28), inner attenuation distance = field6 (+0x24, DARE minDist); field3 (+0x18) is the random-offset radius, NOT attenuation. Day/night bits 0x1/0x2 are NOT set on l1_1 (c=0x80/0x8).
- Remaining: exact per-sample attenuation/pan curve inside dare.dll (client computes volume; 3D pan/rolloff by DARE) - still unverified.

### User oracle observations (2026-12-09, original game, l1_1)

- No continuous `bulk` ambience is heard in the original (bulk is periodic/rare, not a constant loop).
- `mech` plays much quieter in the original than the port's current output.
- Implies the interval/random scheduling (`a,b`), `vol_b`/secondary volume, and/or a different attenuation/volume base matter. The current port approximation (`vol_a`-only continuous loop, linear inner=field6..outer=field7) overestimates bulk presence and mech loudness. Deferred to a P8c-followup / P8d.
