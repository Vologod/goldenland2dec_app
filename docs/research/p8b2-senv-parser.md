# P8-B2 — host-статика: `[0x46D864]` и вызов SENV-парсера

Дата: 2026-12-11. Задача: P8-B2 / Task 1 (static host vtable/parser xrefs).
Статус: static-часть выполнена; тело парсера и live-значение — Task 2/3.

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

## 6. Не утверждается / открыто

- Кто и когда присваивает ненулевой указатель в `0x46D864` (writer — runtime,
  статически не найден). Разрешается live-peek (Task 3).
- Тело функции `vtable[0]` (`0x120BDBC0`, RVA `0xBDBC0`, `Client.dll`) в этой
  задаче не дизассемблировалось; оно отсутствует в `.local/decomp/client`
  (см. P8-B14) — Task 3.
