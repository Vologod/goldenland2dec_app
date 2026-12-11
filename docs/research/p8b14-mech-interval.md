# P8-B14 — `mech +0x2C` (`a`): статические писатели и host-init

Дата: 2026-12-11. Статус: **partial** — статическая часть (Task 1) выполнена;
live-таймлайн и итог A/B/C — Task 2. Решение: D-128 (после Task 2).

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

Т.е. SENV-значение `a=25` сначала пишется в `+0x2C`, затем **безусловно
обнуляется** для записи с `c&0x80` (loop). `b` не обнуляется. `c=0x80`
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

## 5. Host `GoldenLand.exe` — записи записи не найдены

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
  согласуется с оригиналом (проверка порта/итог A/B/C в Task 2).
- Открыто: почему prior live (2026-12-09) видел `a=25` — вероятно, снимок
  до/вне этого ридера либо иная сессия; подтвердить таймлайном Task 2.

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
