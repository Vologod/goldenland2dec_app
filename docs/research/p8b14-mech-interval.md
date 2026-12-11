# P8-B14 — `mech +0x2C` (`a`): статические писатели и host-init

> **Superseded by D-129 (2026-12-11):** loop `a` обнуляется в `Ambience::apply`
> (`interval_min/span=0` при `c&0x80`). Ниже — исторические evidence и исходный
> Outcome B (D-128), а не текущее состояние порта.

Дата: 2026-12-11. Статус: **resolved (outcome B; исправлено P8-B16/D-129)** —
Task 1 (статика) и Task 2 (live-таймлайн + сравнение порта) выполнены; порт
отклонялся на loop-поле `a`, для фикса заведена отдельная задача P8-B16. D-128 — Task 3.

Spec: `docs/specs/2026-12-11-p8b14-mech-interval-design.md`.
План: `docs/plans/2026-12-11-p8b14-mech-interval.md`.

## 0. Вопрос

`BLK_SENV` `l1_1` для mech: `a=+0x2C=25`, `b=+0x30=40`, `c=+0x34=0x80` (loop).
Prior live (2026-12-09) показывал `a=25`, текущий live (2026-12-10/11) — `a=0`.
bulk (`c=0x08`) стабильно `a=14/12`. Нужно статически найти, кто пишет
`+0x2C`/`+0x30` записи менеджера, и есть ли Client-обнуление `a` при `c&0x80`.

## 1. Артефакты

| файл | SHA-256 | ImageBase | проверка |
|---|---|---|---|
| `Client.dll` | `FBF213B4B820E767A529556D0F7E4D29EE2202E7E39C3E49043F49D55DAB5C16` | `0x12000000` | `Get-FileHash`, `llvm-objdump -p` |
| `GoldenLand.exe` | `7854019E6C0A6C2BFDE6425C5799AFCA654D174A31CDAA7A624C3E17842109FF` | `0x00400000` | `Get-FileHash`, `llvm-objdump -p` |

Тулчейн: `llvm-mingw-20261006-ucrt-x86_64\bin\llvm-objdump.exe`;
Ghidra `12.1.4_PUBLIC` (headless) для `GoldenLand.exe`.
Дизассемблер `--x86-asm-syntax=intel --no-show-raw-insn`.

## 2. Модель записи менеджера

- Менеджер — Client-объект `DAT_12110f14` (VA `0x12110F14`, RVA `0x110F14`),
  создаётся `FUN_120be6c4` (RVA `0xBE6C4`); в конструкторе поля менеджера
  `+0x2C`/`+0x30` = 0 — это **не** поля записи (см. §4).
- Записи: `rec = [manager+4] + i*0x3C`, счётчик `[manager+8]`
  (constructor `decompiled.c:124076-124104`; чтения — `FUN_120bcd1c`,
  `FUN_120bd02c`).
- Поля записи: `+0x2C=a`, `+0x30=b`, `+0x34=c`, `+0x38=group`.

## 3. Главный результат: Client vtable[0] обнуляет `a` для `c&0x80`

`Client.dll` vtable менеджера `PTR_LAB_12131e70` (VA; RVA `0x131E70`,
`.data1` file offset `0x116E70`): `c0 db 0b 12` → `vtable[0] = 0x120BDBC0`
(SENV-ридер), `vtable[1] = 0x120BE598`, `vtable[2] = 0x120BE798`.
Host вызывает `vtable[0]` при `BLK_SENV` (`GoldenLand.exe` `0x4272BE`).

**Важно:** `0x120BDBC0` отсутствует в `.local/decomp/client/decompiled.c`
и в `functions.csv` (нет статических callers — вызов только через vtable),
поэтому grep по декомпиляту его не видит. Функция разобрана напрямую
`llvm-objdump` по `Client.dll`, `0x120BDBC0..0x120BE250`.

Выделение массива записей (count × `0x3C`):

```
120bde91: lea edx,[ebx+ebx]     ; ebx = count
120bde94: add edx,edx
120bde96: lea esi,[edx+edx]
120bde99: add esi,esi
120bde9b: add esi,esi
120bde9d: add esi,esi
120bde9f: sub esi,edx           ; esi = count*0x3C
120bdea8: call 0x12003f58       ; alloc(esi)
```

Запись полей (`ebx` = `rec = array + i*0x3C`):

| VA | инструкция | смысл |
|---|---|---|
| `0x120BE03A` | `mov dword ptr [ebx+0x2c],eax` | `rec.a = read_int(SENV)` (в l1_1 = 25) |
| `0x120BE046` | `mov dword ptr [ebx+0x30],eax` | `rec.b = read_int(SENV)` (=40) |
| `0x120BE050` | `and eax,-0x31` | `c &= ~0x30` (сброс бит `0x10|0x20`) |
| `0x120BE053` | `mov dword ptr [ebx+0x34],eax` | `rec.c = c` (=0x80) |
| `0x120BE056` | `test eax,0x80` | loop-флаг |
| `0x120BE05D` | `mov dword ptr [ebx+0x2c],0x0` | **`rec.a = 0` при `c&0x80`** |
| `0x120BE071` | `mov dword ptr [ebx+0x38],eax` | `rec.group = read_int(SENV)` |

Т.е. SENV-значение `a=25` сначала пишется в `+0x2C`, затем **обнуляется
при `c&0x80`** (loop). `b` не обнуляется. `c=0x80`
сохраняется (`-0x31` не трогает `0x80`). Это детерминированное
инициализационное поведение при загрузке, а не поздняя мутация планировщика.

Запись указателя/счётчика в менеджер:

```
120be10a: mov edx,[ebp+0x4]      ; старая array
120be118: mov edx,[esp+0xc]      ; новая array
120be11c: mov [ebp+0x4],edx      ; manager+4 = records
120be11f: mov [ebp+0x8],ebx      ; manager+8 = count
```

## 4. Прочие записи `+0x2C`/`+0x30` — не поля записи

Grep декомпилята по `+ 0x2c) =` / `+ 0x30) =` / `+ 0x2c] =` / `+ 0x30] =`
(все 88 хитов) и скан store-инструкций
`mov dword ptr [reg+0x2c|0x30], …` по дизассемблированному `.text`
`Client.dll`, с разбором попаданий в диапазоне аудио-менеджера
`0x120BC000..0x120BE800`, не дают других писателей **записи** в этом
диапазоне/выборке:

- `FUN_120be6c4` (`0xBE6C4`) — конструктор **менеджера**:
  `param_1[0xb]=+0x2C=0`, `param_1[0xc]=+0x30=0` (`decompiled.c:124079-124090`),
  поля менеджера, не `[manager+4]+i*0x3C`;
- `FUN_120bd79c` / `FUN_120bd8ec` (`0xBD79C`/`0xBD8EC`) — загрузчики
  строк/хэндлов (`this+0x20/+0x24/+0x28/+0x2c/+0x30`), не записи;
- `FUN_120be808` (`0xBE808`) — другой объект (`+0x2c=0x32`, `+0x30=1.0f`);
- остальные хиты — объекты вне аудио-менеджера (RVA `0x21160`, `0x29134`,
  `0x7df0c`, `0x9…`, `0xa…`, `0xd…` и т.п.).

**Caveat (scope).** Это grep по декомпиляту (полный файл, но он теряет
vtable-only функции вроде `0x120BDBC0`) плюс ограниченный разбор store-
инструкций в диапазоне `0x120BC000..0x120BE800`, а не доказанный полный
перебор всего `.text`. Писатель с алиасингом базы записи без явных
`[reg+0x2C/0x30]` и без распознаваемого stride `0x3C` **не исключён на
100%**; вывод «других писателей нет» верен только для этой выборки.

Планировщик `FUN_120bd02c` (`0xBD02C`) запись `a`/`b` **только читает**:

```
120bd053: mov edx,[edi+0x4]        ; records
120bd08d: mov ebp,[edx+esi+0x2c]   ; ebp = a
120bd19a: test al,0x8              ; c&0x8 = random interval
120bd1a2: cmp ebp,[edx+esi+0x30]   ; a < b
```

Ветка `c&0x8` использует `a`/`b` (`now + a*100 + rand*((b-a)*100)`);
ветка `c&0x80` (loop) `a`/`b` не использует. Это согласуется с
`p8b9-scheduler-flags.md`.

## 5. Host `GoldenLand.exe` — записи не найдены

Ghidra (headless, `GoldenLand.exe`, ImageBase `0x00400000`):

- `FindStrings "BLK_SENV"` → `0x00484CA8`; `Xrefs 0x00484CA8` →
  `FUN_00426490` (`0x426490`) на `0x4272AA`.
- `GetClientAPI` (`0x00485698`), `Xrefs` → `FUN_0042c624` (`0x42C624`);
  `GetClientAPI` кладёт указатель менеджера в out-slot 9 (`+0x24`):
  `Client` `0x120CAA9A mov eax,[0x12110f14]`;
  `0x120CAAA8 mov [ebx+0x24],eax` → host `[0x0046D864]`.
- `Xrefs 0x0046D864` — ровно 3 использования, все virtual-call:
  `0x426214` vtable[1] (teardown `FUN_004260e4`), `0x4272BE` vtable[0]
  (SENV reader `FUN_00426490`), `0x42C8E4` shutdown (`FUN_0042c870`).
- SENV-вызов (`0x4272AA..0x4272CD`):

```
4272aa: push 0x484ca8              ; "BLK_SENV"
4272af: lea ecx,[ebp-0x285c]       ; cursor
4272b5: call 0x401000              ; block lookup
4272be: mov ecx,[0x46d864]         ; ecx = manager
4272c4: lea eax,[ebp-0x285c]       ; cursor
4272ca: push eax
4272cb: mov edx,[ecx]              ; vtable
4272cd: call [edx]                 ; vtable[0](cursor)
```

Host не имеет указателя на массив записей и не пишет `rec+0x2C/+0x30`;
заполнение делает Client-ридер (vtable[0]). Отдельного host-писателя
`+0x2C/+0x30` после парсинга SENV **не найдено**.

## 6. Вывод для Task 2/3 (предварительный)

- `a` не «мутирует» планировщиком: Client-ридер при загрузке пишет
  SENV `a` в `rec+0x2C`, затем для `c&0x80` (loop) ставит `a=0`.
- Текущий live `mech a=0` объясняется статикой; `bulk c=0x08` сохраняет
  `a=14/12` (обнуление только для `0x80`).
- Порт: loop (`c&0x80`) не использует `a`/`b`, one-shot bulk использует —
  **устарело — см. §9/§10 (Outcome B)**: порт для loop использует сырое `a`.
- Открыто: почему prior live (2026-12-09) видел `a=25` — вероятно, снимок
  до/вне этого ридера либо иная сессия; вынесено в §11 (residual).

## 7. Команды (воспроизведение)

```powershell
$od="I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin\llvm-objdump.exe"
Get-FileHash 'I:\Games\Златогорье-2\Client.dll' -Algorithm SHA256
Get-FileHash 'I:\Games\Златогорье-2\GoldenLand.exe' -Algorithm SHA256
& $od -p 'I:\Games\Златогорье-2\Client.dll' | Select-String ImageBase
& $od -p 'I:\Games\Златогорье-2\GoldenLand.exe' | Select-String ImageBase

# Client: SENV-ридер vtable[0] (нет в decompiled.c)
& $od -d --x86-asm-syntax=intel --no-show-raw-insn `
  --start-address=0x120bde80 --stop-address=0x120be130 'I:\Games\Златогорье-2\Client.dll'
& $od -d --x86-asm-syntax=intel --no-show-raw-insn `
  --start-address=0x120bd08d --stop-address=0x120bd1b0 'I:\Games\Златогорье-2\Client.dll'
# vtable[0]: VA 0x12131e70 -> .data1 RVA 0x122000 / file 0x107000 ->
# offset 0x116E70 = c0 db 0b 12 (0x120BDBC0)

# Client: direct +0x2c/+0x30 writes (decompiled)
Select-String -Path .local\decomp\client\decompiled.c `
  -Pattern '\+ 0x2c\) =|\+ 0x30\) =|\+ 0x2c\] =|\+ 0x30\] ='

# Host: GetClientAPI slot 9 + SENV virtual call + 3 xrefs to [0x46d864]
& $od -d --x86-asm-syntax=intel --no-show-raw-insn `
  --start-address=0x4272aa --stop-address=0x4272d0 'I:\Games\Златогорье-2\GoldenLand.exe'
& $od -d --x86-asm-syntax=intel --no-show-raw-insn `
  --start-address=0x120caa9a --stop-address=0x120caaac 'I:\Games\Златогорье-2\Client.dll'
# Ghidra: FindStrings BLK_SENV/GetClientAPI; Xrefs 0x484ca8/0x485698/0x46d864;
#         DecompileAt FUN_00426490 / FUN_004260e4 / FUN_0042c870
```

## 8. Live timeline (Task 2)

Дата/время: 2026-12-11, 14:57:50–14:57:59. PID `20492` (`GoldenLand.exe`,
запущен 11:50:21), уровень `l1_1` уже загружен; reload не потребовался.
Инструмент:

```powershell
.\tools\live\gl_live_capture.exe --audio-scan --pid 20492 `
  --out "$env:TEMP\p8b14-t2\p8b14-<N>.txt" --timeout 10
```

10 сэмплов с интервалом ~1 с. Read-only: `OpenProcess(PROCESS_VM_READ|
PROCESS_QUERY_INFORMATION)` + `ReadProcessMemory`; `SeDebugPrivilege` недоступен
(warning), чтение при этом сработало; все запуски `exit=0`. Формат
`gl-audio-live-1`; строка `sound=id|timer|timer_other|x|y|z|radius|vol_a|vol_b|
min|max|a|b|c|d` (README `--audio-scan`), т.е. `+0x04` = `timer`,
`a,b,c` = `+0x2C,+0x30,+0x34`. Заголовки содержат `client_base=0x12000000`,
`manager=0x3e60838`, `count=4`. Файлы оставлены в `%TEMP%\p8b14-t2\`
(не коммитятся: игровые данные).

mech = `id 0xFFFF0003` (`sounds\locations\mech.wav`), bulk = `id 0xFFFF0004`
(`sounds\locations\bulk.wav`).

| # | time | mech `+0x04` | mech a | mech b | mech c | bulk `+0x04` | bulk a | bulk b | bulk c |
|---:|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 0 | 14:57:50 | 11244055 | 0 | 40 | 0x80 | 22472522 | 14 | 43 | 0x08 |
| 1 | 14:57:51 | 11244055 | 0 | 40 | 0x80 | 22472522 | 14 | 43 | 0x08 |
| 2 | 14:57:52 | 11244055 | 0 | 40 | 0x80 | 22472522 | 14 | 43 | 0x08 |
| 3 | 14:57:53 | 11244055 | 0 | 40 | 0x80 | 22472522 | 14 | 43 | 0x08 |
| 4 | 14:57:54 | 11244055 | 0 | 40 | 0x80 | 22476619 | 14 | 43 | 0x08 |
| 5 | 14:57:55 | 11244055 | 0 | 40 | 0x80 | 22478181 | 14 | 43 | 0x08 |
| 6 | 14:57:56 | 11244055 | 0 | 40 | 0x80 | 22478181 | 14 | 43 | 0x08 |
| 7 | 14:57:57 | 11244055 | 0 | 40 | 0x80 | 22478181 | 14 | 43 | 0x08 |
| 8 | 14:57:58 | 11244055 | 0 | 40 | 0x80 | 22478181 | 14 | 43 | 0x08 |
| 9 | 14:57:59 | 11244055 | 0 | 40 | 0x80 | 22481977 | 14 | 43 | 0x08 |

Наблюдения:

- mech (`c=0x80`, loop): `a` стабильно `0` во всех 10 сэмплах; `b=40`,
  `c=0x80` не меняются; `+0x04=11244055` **заморожен** (`< timer_now`).
- bulk (`c=0x08`, random interval): `a=14`, `b=43`, `c=0x08` не меняются;
  `+0x04` **продвигается** (22472522 → 22476619 → 22478181 → 22481977),
  т.е. запись пере-взводится после проигрывания.
- Дополнительные `c=0x08` записи также сохраняют `a≠0`
  (`0xFFFF0005` a=14 b=31, `0xFFFF0006` a=12 b=31) и пере-взводятся — контроль
  того, что ненулевое `a` присуще только не-loop записям.

Переход `25→0` на ~1 с polling не наблюдаем: по Task 1 SENV-ридер пишет
`a`, затем в том же load-time вызове обнуляет его при `c&0x80`
(`0x120BE03A` store, `0x120BE05A..05D` zero). Окно короче одного сэмпла;
reload не помогает. Live steady-state `a=0` совпадает со статикой.

## 9. Сравнение порта (исторический срез до D-129)

Разбор `src/assets` + `src/audio` + тестов на момент D-128 (код тогда не менялся;
строки `ambience.cpp:67-69` отражают старую версию, до фикса P8-B16).

- Парсер сохраняет сырое SENV-значение без Client-обнуления:
  `src/assets/src/lvl.cpp:183` читает `sound.a`; `src/game/src/level_loader.cpp:96`
  копирует `environment` как есть; real-тест закрепляет `a=25` для loop:
  `tests/assets/test_audio_real.cpp:66-68` (`mech.a == 25`, `mech.b == 40`,
  `mech.c == 0x80`). Проверено запуском:
  `gl_assets_real_tests.exe --test-case="*BLK_SENV*"` → 21/21 assertions pass.
- `Ambience::apply` (`src/audio/src/ambience.cpp:67-69`):
  `interval_min_ms = deciseconds_to_ms(sound.a)` — **всегда**, включая loop;
  `interval_span_ms` задаётся только при `c&0x8`, поэтому для loop `c=0x80`
  `b` действительно игнорируется.
- `interval_ms` (`ambience.cpp:74-82`) = `a*100 + rand*(b-a)*100`; `schedule`
  (`84-88`) ставит `next_ms = now + interval`; grace (`173-177`) =
  `max(interval_min_ms, 250)`.
- Тест порта прямо показывает, что loop уважает `a` при первом старте:
  `tests/audio/test_ambience.cpp:108-131` — loop с `a=10` (1000 мс) не
  открывается на первом `update(1000)`, а открывается на `update(2000)`.
  Запуск `gl_audio_tests.exe --test-case="*schedules only*,*loop*,*interval*"`
  → 8/8 pass.
- bulk (`c=0x08`) в порте использует `a,b` так же, как оригинал:
  `ambience.cpp:68-79` даёт `1400 + rand*2900` мс при `a=14,b=43`; тесты
  `test_ambience.cpp:133-147` (span 0x8) и `149-173` (пере-взвод one-shot)
  проходят. Live bulk `a=14,b=43` — контроль.

Итог сравнения (исторический): `b` (span) для loop порт игнорировал — совпадает
с оригиналом; `a` (min-interval) для loop порт **не** игнорировал
(`interval_min_ms=2500` при `a=25`) и использовал его для начального `schedule`
и pending grace. Оригинал же держит для loop `a=0` и в ветке `c&0x80` `a/b` не
читает. Поведенческая разница была: mech-loop стартовал примерно через
`a*100 = 2500` мс после загрузки уровня, а не сразу (и дольше ждал pending
grace), т.к. порт не воспроизводил Client-обнуление `a` для `c&0x80`. Закрыто
P8-B16/D-129 (`interval_min/span=0` для loop).

## 10. Итог A/B/C

**B — порт отклонялся на loop-пути (`loop` использовал `a`); закрыто P8-B16/D-129.**

- Инициализация `a=0` для `c&0x80` — детерминированная load-time операция
  Client-ридера (Task 1), live подтверждает steady-state `a=0` (Task 2);
  это не runtime-мутация планировщика.
- Порт не обнулял `a` для loop и применял его как `interval_min_ms` при
  первом планировании/grace; это была отдельная задача (код в том срезе не
  менялся; реализовано P8-B16/D-129). Варианты фикса: (1) воспроизвести Client-обнуление
  (`a=0` при `c&0x80`) в парсере/apply; либо (2) для loop игнорировать
  `interval_min` при начальном `schedule`/grace. Предпочтителен (1) — зеркалит
  оригинал и сохраняет сырой SENV у `LvlEnvSound` только как данные.
- `b` для loop и `a,b` для one-shot (`c&0x08`) уже совпадают с оригиналом.

D-128 и запись отдельной задачи — Task 3.

## 11. Остаточный вопрос (residual)

- **Provenance prior-live `a=25` (2026-12-09) не подтверждён.** Текущий live
  (Task 2, 10 сэмплов) показывает steady-state `a=0`; переход `25→0` не
  наблюдаем на ~1 с polling, reload не помогает. Наиболее вероятно — снимок
  до/вне вызова Client-ридера либо иная сессия; таймлайном Task 2 это не
  закрыто.
- Это расхождение **не меняет Outcome B**: статика (`0x120BE05D`, zeroing при
  `c&0x80`) и текущий live (`a=0`) задают loop-путь независимо от provenance
  prior-live. Пункт остаётся открытым как отдельный residual, а не как
  основание для пересмотра исхода.
