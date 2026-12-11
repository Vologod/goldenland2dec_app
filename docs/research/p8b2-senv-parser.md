# P8-B2 — host-статика: `[0x46D864]` и вызов SENV-парсера

Дата: 2026-12-11. Задача: P8-B2 / Task 1 (static host vtable/parser xrefs),
Task 3 (live vtable + тело парсера).
Статус: static + live выполнены; **B2 закрыт (D-133)** — см. §7–§9.

Scope: только статические ссылки/записи `GoldenLand.exe` на глобал `0x46D864`
и характер вызова на call-site `0x427280..0x427320`. Production-код не менялся.

## 1. Артефакты

| файл | SHA-256 | ImageBase | проверка |
|---|---|---|---|
| `GoldenLand.exe` | `7854019E6C0A6C2BFDE6425C5799AFCA654D174A31CDAA7A624C3E17842109FF` | `0x00400000` | `Get-FileHash`, `llvm-objdump -p` |
| `Client.dll` | `FBF213B4B820E767A529556D0F7E4D29EE2202E7E39C3E49043F49D55DAB5C16` | `0x12000000` | `Get-FileHash`, `llvm-objdump -p` |

Тулчейн: `llvm-mingw-20261006-ucrt-x86_64\bin\llvm-objdump.exe`;
Ghidra `12.1.4_PUBLIC` (headless, анализ `GoldenLand.exe`).
Дизассемблер: `--x86-asm-syntax=intel --no-show-raw-insn`.

## 2. Call-site `BLK_SENV` (`FUN_00426490`, RVA `0x26490..0x2788C`)

Ключевой фрагмент (VA; RVA = VA − `0x400000`):

```text
4272aa:  push 0x484ca8                 ; "BLK_SENV" (.data1 VA 0x484CA8)
4272af:  lea  ecx, [ebp - 0x285c]      ; ecx = локальный SENV-блок
4272b5:  call 0x401000                 ; bool-проверка блока по имени
4272ba:  test eax, eax
4272bc:  je   0x4272cf
4272be:  mov  ecx, dword ptr [0x46d864] ; ecx = *(0x46D864) — указатель на объект
4272c4:  lea  eax, [ebp - 0x285c]      ; аргумент = &BLK_SENV
4272ca:  push eax
4272cb:  mov  edx, dword ptr [ecx]     ; edx = vtable объекта
4272cd:  call dword ptr [edx]          ; vtable[0](&BLK_SENV)
```

Смысл: `0x46D864` (VA; RVA `0x6D864`) — **глобальный указатель на объект**
(не сам объект: `ecx = [0x46D864]`, затем `edx = [ecx]` = vtable). Вызов идёт
через `vtable[0]`; единственный аргумент — указатель на локальный блок
`BLK_SENV` по `[ebp-0x285C]`, который непосредственно перед вызовом проверялся
`sub_401000` со строкой `"BLK_SENV"` (VA `0x484CA8`). Следом тем же способом
обрабатывается `"BLK_DOOR"` (VA `0x484CB4`).

Второе статическое чтение — teardown-путь `FUN_004260E4`
(RVA `0x260E4..0x26230`):

```text
426214:  mov  ecx, dword ptr [0x46d864]
42621a:  test ecx, ecx
42621c:  je   0x426223
42621e:  mov  eax, dword ptr [ecx]
426220:  call dword ptr [eax + 0x4]    ; vtable[1](), без аргументов
```

То есть объект имеет минимум два слота: `vtable[0]` — обработка SENV-блока
(с аргументом), `vtable[1]` — завершение/сброс без аргументов.

## 3. Статические ссылки и записи `0x46D864`

Полный поиск по `.text` и `.text1` (`objdump -d | Select-String '46d864'`)
даёт **две** ссылки, обе — чтения: `0x426214` и `0x4272BE` (см. §2).
Ghidra (`getReferencesTo(0x46D864)`) даёт три ссылки:

| откуда (VA / RVA) | тип | инструкция | наблюдение |
|---|---|---|---|
| `0x00426214` / `0x26214` | READ | `mov ecx,[0x46d864]` | teardown, `vtable[1]` |
| `0x004272BE` / `0x272BE` | READ | `mov ecx,[0x46d864]` | `BLK_SENV`, `vtable[0]` |
| `0x0042C8E4` / `0x2C8E4` | WRITE | `mov [edx+0x24],eax` | **только обнуление** |

Разбор единственной статической записи (`FUN_0042C870`, RVA `0x2C870..0x2C92D`):

```text
42c8c3:  mov  edx, 0x46d840    ; edx = база структуры
42c8c8:  xor  eax, eax         ; eax = 0
...
42c8e4:  mov  dword ptr [edx + 0x24], eax   ; 0x46d840 + 0x24 = 0x46D864
```

Это zero-init поля в составе очистки структуры `0x46D840`; **не** присваивание
рабочего указателя. Значение `0x46D864` в файле нулевое: `RVA 0x6D864` лежит в
`.data` (`VirtualAddress 0x445000`, `VirtualSize 0x39E58`, `PointerToRawData
0x45000`, `SizeOfRawData 0x7000`); смещение в секции `0x6D864 − 0x45000 =
0x28864 > 0x7000`, т.е. область BSS и при загрузке обнуляется. Ghidra читает
там `00 00 00 00 00 00 00 00`.

Дополнительно проверено:

- Поиск little-endian указателя `64 D8 46 00` по всему файлу даёт только два
  вхождения — внутри инструкций call-site (`file offset 0x26216` и `0x272C0`).
  Указателей на `0x46D864` из таблиц/данных нет.
- Полный дизассемблер `Client.dll` (`.text`/`.text1`) не содержит абсолютной
  ссылки `0x46D864`; отдельного статического writer'а в `Client.dll` нет.

**Вывод:** статически находится только обнуление `0x46D864`; присваивание
рабочего (ненулевого) указателя идёт по runtime-пути, не видимому статически
(регистрация/инициализация через указатель, без абсолютной ссылки на глобал).
Конкретный writer **не утверждается** — его должен разрешить live-peek (Task 3).

## 4. Кросс-ссылка на уже принятую статику P8-B14

По `docs/research/p8b14-mech-interval.md` §3 vtable менеджера — Client
`PTR_LAB_12131E70` (VA `0x12131E70`, RVA `0x131E70`, `.data1` file offset
`0x116E70`), где `vtable[0] = 0x120BDBC0` (SENV-ридер), `vtable[1] =
0x120BE598`, `vtable[2] = 0x120BE798`. Байты перепроверены здесь напрямую:

```text
file 0x116E70: c0 db 0b 12 | 98 e5 0b 12 | 98 e7 0b 12
               = 0x120BDBC0 | 0x120BE598 | 0x120BE798
```

Это согласуется с гипотезой, что `[0x46D864]` указывает на Client-менеджер,
но сам указатель задаётся в runtime; в этой заметке факт присваивания не
зафиксирован. Проверка соответствия — Task 3.

## 5. Команды проверки

```powershell
$od="I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin\llvm-objdump.exe"
$exe='I:\Games\Златогорье-2\GoldenLand.exe'
Get-FileHash $exe -Algorithm SHA256
& $od -p $exe | Select-String ImageBase
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x427280 --stop-address=0x427320 $exe
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x42c8a0 --stop-address=0x42c930 $exe
# Ghidra headless: getReferencesTo(0x46D864) -> READ 0x426214, READ 0x4272BE, WRITE 0x42C8E4
```

## 6. Не утверждается / открыто (static, Task 1 — теперь разрешено в §7–§9)

- ~~Кто и когда присваивает ненулевой указатель в `0x46D864`~~ — разрешено
  live-peek (Task 3, §7): `[0x46D864] = 0x03E18BE8` (Client SENV-менеджер).
- ~~Тело функции `vtable[0]` (`0x120BDBC0`, RVA `0xBDBC0`, `Client.dll`) не
  дизассемблировано~~ — дизассемблировано/сверено в §8 (Toolchain
  `llvm-objdump`), отсутствует в `.local/decomp/client`.

## 7. Live-разрешение vtable (Task 3, read-only)

PID `11864` (`GoldenLand.exe`, уровень `l1_1`), инструмент
`tools/live/gl_live_capture.exe --peek`
(`OpenProcess(PROCESS_VM_READ|PROCESS_QUERY_INFORMATION)` + `ReadProcessMemory`;
без attach/записи). Цепочка:

| адрес | содержимое | смысл |
|---|---|---|
| `0x0046D864` (глобал, RVA `0x6D864`) | `e8 8b e1 03` = `0x03E18BE8` | `[0x46D864]` = указатель на объект-менеджер |
| `0x03E18BE8 + 0x00` | `70 1e 13 12` = `0x12131E70` | vtable = `PTR_LAB_12131E70` (`Client.dll`) |
| `0x03E18BE8 + 0x04` | `0x04566A80` | `*(manager+0x04)` — массив записей |
| `0x03E18BE8 + 0x08` | `0x00000004` | `*(manager+0x08)` — count = 4 |
| `0x12131E70 + 0x00` (slot0) | `c0 db 0b 12` = `0x120BDBC0` | **SENV-парсер** (`vtable[0]`) |
| `0x12131E70 + 0x04` (slot1) | `0x120BE598` | деструктор/сброс (inferred, unverified) |
| `0x12131E70 + 0x08` (slot2) | `0x120BE798` | третий метод |

Слот0 `0x120BDBC0` = `Client.dll` VA, RVA `0xBDBC0` (`ImageBase 0x12000000`).
Это ровно статический кандидат §4 (`PTR_LAB_12131E70[0]`). `call [edx]`
(`0x4272CD`) идёт в `0x120BDBC0`.

Примечание к подсказке задачи: 32 байта по `0x46D864` — это непрерывный блок
BSS-глобалов, а не поля объекта. `0x03FE4FB8` — второй dword по `0x46D868`
(другой объект, vtable `0x1212DA78`), а не «таблица объекта»; «slot0 =
`0x0449B1D8`» получен чтением глобала, а не `[obj]`. Реальная цепочка —
`[0x46D864] → [obj] → 0x12131E70 → slot0 0x120BDBC0` (подтверждено
отдельными peek'ами `0x03E18BE8` и `0x12131E70`).

## 8. Тело парсера `0x120BDBC0` (`Client.dll`, RVA `0xBDBC0`)

`__thiscall` (`ecx` = менеджер, `ebp`), один аргумент — блочный ридер
`BLK_SENV` (`[esp+0x130]`). `llvm-objdump` `0x120BDBB0..0x120BE150`
(полное тело `0x120BDBC0..0x120BE22F`). Считыватели — `0x12001190`
(u32, default `-1`) и `0x12001170` (float, default `-1.0f`); обе через
`0x12001218` (курсор `+0xc`, буфер `+0x10`, длина `+0x8`).

Заголовок `BLK_SENV` (16 B): `u32` (`0x120BDBE0`→`manager+0xc`), три float
`-1.0f` (`manager+0x10/+0x14/+0x18`), затем `u32 count` (`0x120BDC34`),
далее три строки music/day/night (`0x120BDC50..0x120BDE84`).

Массив записей (`0x120BDE89`): `esi = count * 0x3C` (`0x120BDE91-9F`;
64c−4c = `0x3C`), выделяет `count * 0x3C` байт `0x120BDEA8`; инициализация каждой
записи на `0x120BDEC6-0x120BDF22` (stride `+0x3C`).

Чтение одной записи (`0x120BDF2C..0x120BE084`): строка пути
(`len` `0x120BDF5D` → alloc `0x120BDF88` → copy `0x120BDFB2`; `[rec+0x08]`),
затем **8 float** и **4 u32** (ровно 48 B; строка — отдельно):

| источник (48 B) | запись (0x3C) | инструкция | роль (P8c §2) |
|---|---|---|---|
| path (u32 len + bytes) | `+0x08` | `0x120BDF5D/BFB2` | путь |
| float 0 `x` | `+0x0c` | `0x120BDFB7` | source x |
| float 1 `y` | `+0x10` | `0x120BDFC6` | source y |
| float 2 `z` | `+0x14` | `0x120BDFD5` | source z |
| float 3 (5.0) | `+0x18` | `0x120BDFE4` | радиус random-position (`c&0x4`) |
| float 4 `vol_a` (1.0) | `+0x1c` | `0x120BDFF3` | **EAX-mix** |
| float 5 `vol_b` | `+0x20` | `0x120BE002` | доля громкости |
| float 6 `field6` | `+0x24` | `0x120BE011` | min distance |
| float 7 `field7` | `+0x28` | `0x120BE020` | max distance = гейт |
| `a` | `+0x2c` | `0x120BE03A` | базовый интервал (мин) |
| `b` | `+0x30` | `0x120BE046` | интервал max |
| `c` | `+0x34` | `0x120BE053` | флаги (см. ниже) |
| `d` | `+0x38` | `0x120BE071` | группа/приоритет |

Детали `c`: `0x120BE050 and eax,-0x31` снимает биты `0x10`/`0x20` перед
записью `+0x34`; `0x120BE056 test eax,0x80` → при loop `0x120BE05D`
пишет `[rec+0x2c]=0` (обнуление `a` для loop, ср. P8-B14/P8-B16/D-129).

Live-дамп массива `0x04566A80`, 4×`0x3C` (PID `11864`), подтверждает
последовательный маппинг: rec0 mech `x=7,y=13,z=0` `+0x18=5.0`,
`+0x1c=1.0`, `+0x20=1.0`, `+0x24=4.1`, `+0x28=63.8`, `+0x2c=0` (loop
zeroed), `+0x30=40`, `+0x34=0x80`, `+0x38=0`; rec1 bulk `x=26,y=53`,
`+0x1c=1.0`, `+0x20=0.70`, `+0x24=3.9`, `+0x28=60.5`, `+0x2c=14`,
`+0x30=43`, `+0x34=0x08`; rec2/rec3 аналогично (`29/69`,`86/49`).

## 9. Итог (Outcome A, D-133)

Парсер разрешён: `0x4272CD call [edx]` → `[0x46D864]=0x03E18BE8` →
`vtable 0x12131E70` → slot0 **`Client.dll 0x120BDBC0`**, читает 48 B
(`path`,`8×float`,`4×u32`) и пишет записи stride **`0x3C`**. Порядок
полей и live-значения совпадают с портом:

- `field6 → +0x24` (inner/min), `field7 → +0x28` (outer/max, гейт),
  `vol_b → +0x20` (gain) — порт использует именно их
  (`ambience.cpp:61-64`), совпадение;
- `radius (float3) → +0x18` — радиус random-position (`c&0x4`), порт его
  не моделирует (отдельный долг P8-B9 `0x4`, на gate не влияет);
- `vol_a (float4) → +0x1c` = EAX-mix; порт игнорирует (EAX no-op, P8-B7/D-126);
- `a,b,c,d → +0x2c/+0x30/+0x34/+0x38`; loop `c&0x80` обнуляет `+0x2c`, что
  порт зеркалит (P8-B16/D-129).

Прежняя **гипотеза §4** (`radius→+0x28`, `vol_a→+0x20`) **опровергнута**:
`+0x28` — это `field7`, `+0x20` — `vol_b`. Порт реализовал правильные
поля (`field6/field7/vol_b`), поэтому расхождения с портом **нет** →
**Outcome A**, **P8-B2 закрыт**.
