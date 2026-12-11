# P8-B5 — DS3D speaker geometry (research)

Дата: 2026-12-11. Статус: static-гейт Task 1 + read-only проба Task 2
(outcome A) плана `docs/plans/2026-12-11-p8b5-ds3d-geometry.md`; spec
`docs/specs/2026-12-11-p8b5-ds3d-geometry-design.md`. Решение — D-130
(принято 2026-12-11). Production-код не меняется.

Вопрос P8-B5: подтверждает ли оригинал stereo-геометрию `[-90°,+90°]`,
принятую портом (P8-11 `partial`), или использует другую конфигурацию.

Task 1 (этот документ) — **только static**: дизассемблирование DARE
`GetSpeakerConfig`/`SetSpeakerConfig`/`Init`, поиск хранения конфига и
сопоставление `DSSPEAKER_CONFIG`/`DSSPEAKER_GEOMETRY` с углами. Реальная
конфигурация этой машины измеряется read-only пробой в Task 2; здесь она
**не утверждается**.

---

## 1. Бинарник и инструменты

| файл | SHA-256 | формат | ImageBase |
|---|---|---|---|
| `I:\Games\Златогорье-2\dare.dll` | `5060B2A671619744E09B3B1FEA9354BE023A89D8759F5083DF3BDAA20D2D9A31` | PE32 `coff-i386` | `0x10000000` |

- `SPEAKER`/`DSSPEAKER` макросы: `dsound.h` из тулчейна
  `.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\include\dsound.h:389-409`
  (значения совпадают с Windows SDK `dsound.h`).
- Дизассемблер: `llvm-objdump` (`--x86-asm-syntax=intel`).
- Данные (jump/byte-таблицы, строки) прочитаны из файла по `RVA = VA − ImageBase`
  (секция `.text` `RawPtr == VMA == 0x1000`; `.rdata` `RawPtr == VMA == 0x24000`).
- Wine — кросс-проверка семантики geometry (см. §5): `dlls/dsound/dsound.c`
  (`DSOUND_ParseSpeakerConfig`, `DirectSoundDevice_Create`),
  `dlls/dsound/sound3d.c` (использование `speaker_angles`),
  `dlls/dsound/primary.c`. Источник: wine-mirror/wine `master`.

Экспорты (VA / RVA; RVA = VA − `0x10000000`):

| экспорт | VA | RVA |
|---|---|---|
| `_DARE_GetSpeakerConfig@4` | `0x1000a3f0` | `0xa3f0` |
| `_DARE_SetSpeakerConfig@4` | `0x1000a2b0` | `0xa2b0` |
| `_DARE_Init@16` | `0x10002b80` | `0x2b80` |
| `_DARE_Free@0` | `0x10003020` | `0x3020` |

Глобалы (BSS в `.data`):

| VA | RVA | смысл |
|---|---|---|
| `0x1016103c` | `0x16103c` | `IDirectSound8*` (`g_pdsound`), читается Get/Set/Init |
| `0x10161078` | `0x161078` | код последней ошибки DARE (`g_last_error`), малые int (3/8/0xE) |

`0x10001000` — внутренняя variadic-функция лога DARE (не DirectSound);
форматы: `0x100261b4` = `"DARE_Init( device = %d, freq = %d, flags = 0x%08x, hWnd = 0x%08x )"`,
`0x10026e34` = `"DARE_SetSpeakerConfig( DWORD = %d )"` (Get использует тот же
формат), `0x100261f8` = `"DARE_Free()"`.

---

## 2. Дизассемблер

### 2.1 `DARE_GetSpeakerConfig@4` (VA `0x1000a3f0`, RVA `0xa3f0`)

`__stdcall(DWORD *config)`. Ключевой поток:

```
push esi; mov esi,[esp+8]          ; esi = config
test esi,esi; jne ...              ; config==NULL → return 0
mov eax,[esi]; push eax; push 0x10026e34; call 0x10001000   ; log
mov eax,[0x1016103c]               ; eax = g_pdsound
test eax,eax; jne 0x1000a426
  mov [0x10161078],8; ret 4        ; не инициализирован → g_last_error=8, return 0
0x1000a426:
  lea edx,[esp+8]; mov [esp+8],0
  mov ecx,[eax]; push edx; push eax; call [ecx+0x20]   ; IDirectSound8::GetSpeakerConfig(&local)
  test eax,eax; jge 0x1000a443
  xor eax,eax; ret 4               ; HRESULT<0 → return 0
0x1000a443:
  mov eax,[esp+8]                  ; local = DWORD из DirectSound
  mov ecx,eax; and ecx,0xff; dec ecx; cmp ecx,5; ja 0x1000a517
  jmp [4*ecx + 0x1000a528]         ; remap по DSSPEAKER_CONFIG(low byte)
```

`[ecx+0x20]` — слот 8 vtable `IDirectSound8` = `GetSpeakerConfig`
(`dsound.h:592`; порядок: … Compact=`0x1c`, GetSpeakerConfig=`0x20`,
SetSpeakerConfig=`0x24`). Т.е. **`DARE_GetSpeakerConfig` действительно вызывает
`IDirectSound8::GetSpeakerConfig`** и переписывает результат в DARE-enum,
возвращаемый через `*config`.

Reads of the jump/byte tables (file) дают полное отображение:

- Jump-таблица `0x1000a528` индексируется `DSSPEAKER_CONFIG−1` (config 1..6):
  `[0]→0x1000a46f`, `[1]→0x1000a47e`, `[2]→0x1000a48d`, `[3]→0x1000a4ab`,
  `[4]→0x1000a49c`, `[5]→0x1000a460`.
- Store-блоки: `0x1000a46f`→`*config=0`, `0x1000a47e`→`2`, `0x1000a48d`→`3`,
  `0x1000a49c`→`4`, `0x1000a460`→`1`; `0x1000a517`→`0xFFFFFFFF`
  (config 0 или >6 → «unknown»); `0x1000a508`→`5`.
- `DSSPEAKER_CONFIG==4` (STEREO) идёт в `0x1000a4ab`:
  ```
  shr eax,0x10; and eax,0xff       ; eax = DSSPEAKER_GEOMETRY
  add eax,-5; cmp eax,0xaf; ja 0x1000a508   ; вне [5,184] → *config=5
  mov dl, byte[eax+0x1000a554]     ; byte-map geometry→idx
  jmp [4*edx + 0x1000a540]
  ```
  `0x1000a540`: `[0]→0x1000a4ea`(*=6), `[1]→0x1000a4db`(*=7),
  `[2]→0x1000a4cc`(*=8), `[3]→0x1000a4f9`(*=9), `[4]→0x1000a508`(*=5).
  Byte-map `0x1000a554[geometry−5]`: 5→0, 10→1, 20→2, 180→3, **иначе 4**.

### 2.2 `DARE_SetSpeakerConfig@4` (VA `0x1000a2b0`, RVA `0xa2b0`)

`__stdcall(DWORD config)` — принимает DARE-enum. `config` (`esi`) логируется
(формат `0x10026e34`). Затем:

```
mov eax,[0x1016103c]
test eax,eax; jne 0x1000a2dc
  mov [0x10161078],8; xor eax,eax; ret 4    ; не инициализирован → 0
0x1000a2dc:
  cmp esi,9; ja 0x1000a2d6                   ; enum>9 → return 0
  jmp [4*esi + 0x1000a3c8]                    ; 10-entry таблица
```

Jump-таблица `0x1000a3c8` (прочитана из файла) и DS-значение каждой ветки
(`push imm; mov ecx,[eax]; push eax; call [ecx+0x24]` = слот 9 vtable =
`IDirectSound8::SetSpeakerConfig`):

| DARE-enum | addr | push | DSSPEAKER_CONFIG | DSSPEAKER_GEOMETRY |
|---|---|---|---|---|
| 0 | `0x1000a2e8` | `1` | HEADPHONE(1) | — |
| 1 | `0x1000a2fd` | `6` | 5POINT1(6) | — |
| 2 | `0x1000a312` | `2` | MONO(2) | — |
| 3 | `0x1000a327` | `3` | QUAD(3) | — |
| 4 | `0x1000a33c` | `5` | SURROUND(5) | — |
| 5 | `0x1000a351` | `4` | STEREO(4) | — |
| 6 | `0x1000a366` | `0x50004` | STEREO(4) | MIN(5) |
| 7 | `0x1000a37e` | `0xa0004` | STEREO(4) | NARROW(10) |
| 8 | `0x1000a396` | `0x140004` | STEREO(4) | WIDE(20) |
| 9 | `0x1000a3ae` | `0xb40004` | STEREO(4) | MAX(180) |

Возврат: `HRESULT>=0 ? 1 : 0`. **`DARE_SetSpeakerConfig` не хранит конфиг в
DARE** — только форвардит `IDirectSound8::SetSpeakerConfig(combined)`.

### 2.3 `DARE_Init@16` (VA `0x10002b80`, RVA `0x2b80`)

`__stdcall(int device, int freq, unsigned flags, HWND hWnd)`. Создаёт
DirectSound-объект в `[0x1016103c]`, затем (по дизассемблеру
`0x10002b80–0x10003014`) вызывает:

- helper `0x1000aa86` (создание DS-объекта, пишет `g_pdsound`);
- `[ecx+0x18]` — `IDirectSound8::SetCooperativeLevel(hwnd, 2)`;
- `[ecx+0x10]` — `IDirectSound8::GetCaps` (DSCAPS, size `0x60`);
- `[ecx+0xc]`  — `IDirectSound8::CreateSoundBuffer` (primary);
- `0x10002f9e` `call _DARE_SetEAXParameters@16` (EAX, P8-B7) и инициализацию
  listener/буферов.

Прогон по всему телу Init (`0x10002b80–0x10003014`) **не содержит** `call`
на `0x1000a2b0` (`SetSpeakerConfig`) или `0x1000a3f0` (`GetSpeakerConfig`).
⇒ **`DARE_Init` не инициализирует и не задаёт speaker config**; он остаётся
таким, каким его отдаёт DirectSound/устройство.

---

## 3. Где хранится конфигурация

- **Нет отдельного DARE-глобала конфигурации.** `Get`/`Set` только
  читают/пишут `g_pdsound` и `g_last_error` (малые коды ошибок); сам
  speaker config живёт внутри объекта DirectSound и возвращается
  `IDirectSound8::GetSpeakerConfig`.
- Поскольку `DARE_Init` не вызывает `SetSpeakerConfig`, действующая
  конфигурация = **значение DirectSound по умолчанию** (из OS/устройства),
  пока кто-то не вызовет `DARE_SetSpeakerConfig`/`IDirectSound8::SetSpeakerConfig`.
- Вызывает ли `Client.dll`/`GoldenLand.exe` `DARE_SetSpeakerConfig` — вне
  Task 1 (DARE static). Проверяется в Task 2 (проба) и, опционально, live.

Поиск «конфиг-глобала»: проверены все глобальные обращения в трёх экспортах
(`0x1016103c`, `0x10161078`, `0x10026e34`, `0x100261b4`, `0x100261f8`) и
полное тело `DARE_Init`; выделенного хранилища enum/config не найдено.

---

## 4. DARE enum ↔ `DSSPEAKER` (сводка, обе стороны согласованы)

`DSSPEAKER_CONFIG(a) = a & 0xFF`, `DSSPEAKER_GEOMETRY(a) = (a>>16) & 0xFF`
(`dsound.h:408-409`). Get/Set взаимно-обратны:

| DARE-enum | Set → DS value | DSSPEAKER_CONFIG | DSSPEAKER_GEOMETRY | Get (low byte/geometry) → enum |
|---|---|---|---|---|
| 0 | `0x1` | HEADPHONE(1) | — | 1 → 0 |
| 1 | `0x6` | 5POINT1(6) | — | 6 → 1 |
| 2 | `0x2` | MONO(2) | — | 2 → 2 |
| 3 | `0x3` | QUAD(3) | — | 3 → 3 |
| 4 | `0x5` | SURROUND(5) | — | 5 → 4 |
| 5 | `0x4` | STEREO(4) | (generic) | 4 + прочие geometry → 5 |
| 6 | `0x50004` | STEREO(4) | MIN(5) | 4+geom5 → 6 |
| 7 | `0xa0004` | STEREO(4) | NARROW(10) | 4+geom10 → 7 |
| 8 | `0x140004` | STEREO(4) | WIDE(20) | 4+geom20 → 8 |
| 9 | `0xb40004` | STEREO(4) | MAX(180) | 4+geom180 → 9 |

Get распознаёт геометрию **точно** 5/10/20/180; любое другое значение (и
config 0 / >6) → generic/unknown (`5` / `0xFFFFFFFF`). Замечание: enum
`6..9` — это STEREO с явной геометрией, а `5` — STEREO без неё.

---

## 5. Геометрия → углы спикеров

### 5.1 `dsound.h` (значения)

`dsound.h:402-405`:

| макрос | значение | комментарий `dsound.h` |
|---|---|---|
| `DSSPEAKER_GEOMETRY_MIN` | `0x05` | 5 degrees |
| `DSSPEAKER_GEOMETRY_NARROW` | `0x0A` | 10 degrees |
| `DSSPEAKER_GEOMETRY_WIDE` | `0x14` | 20 degrees |
| `DSSPEAKER_GEOMETRY_MAX` | `0xB4` | 180 degrees |

Т.е. geometry — угловой **разброс** между парой спикеров (градусы), а не
абсолютный угол.

### 5.2 Wine `DSOUND_ParseSpeakerConfig` (действующее отображение в углы)

`dlls/dsound/dsound.c` (master), ключевой фрагмент:

```c
case DSSPEAKER_STEREO:
case DSSPEAKER_HEADPHONE:
    device->speaker_angles[0] = M_PI/180.0f * -90.0f;
    device->speaker_angles[1] = M_PI/180.0f *  90.0f;
    device->num_speakers = 2;
    ...
```

⇒ для **STEREO и HEADPHONE** углы спикеров = `[-90°,+90°]` **независимо от
поля geometry** (MIN/NARROW/WIDE/MAX). `DSOUND_Calc3DBuffer`
(`sound3d.c`) затем использует `device->speaker_angles` для панорамы.

Дефолт устройства в Wine — `DirectSoundDevice_Create`:
`device->speaker_config = DSSPEAKER_COMBINED(DSSPEAKER_STEREO, DSSPEAKER_GEOMETRY_WIDE)`
→ STEREO|WIDE → по этой ветке `[-90°,+90°]`. Это совпадает с ожиданием брифа
(`DSSPEAKER_STEREO|DSSPEAKER_GEOMETRY_WIDE` → `[-90°,+90°]`).

Другие конфигурации (`speaker_angles`, градусы):

| config | angles (Wine) | num |
|---|---|---|
| MONO | `[0]` | 1 |
| STEREO / HEADPHONE | `[-90, +90]` | 2 |
| QUAD | `[-135,-45,+45,+135]` | 4 |
| 5POINT1 (BACK) | `[-135,-45,0,+45,+135,(LFE)]` | 6 |
| 5POINT1_SURROUND | `[-90,-30,0,+30,+90,(LFE)]` | 6 |
| 7POINT1_WIDE | `[-135,-45,0,+45,+135,-10,+10,(LFE)]` | 8 |
| 7POINT1_SURROUND | `[-135,-45,0,+45,+135,-90,+90,(LFE)]` | 8 |

### 5.3 Caveat (не overclaim)

- Wine — **reference-семантика**, не Microsoft `dsound.dll`. Порт P8d извлёк
  tangent-pan из MS `dsound.dll`, а фактические углы MS лежат в
  `CMultiPan3dObject owner+0xac` (count) / `owner+0xb0` (double[]) —
  `docs/research/p8d-ds3d-distance-pan.md` §2/§5.4. Эта задача их **не
  снимает**: реальная конфигурация этой машины измеряется read-only пробой
  (Task 2), опционально — live-чтением `owner+0xb0`.
- Static DARE доказывает: (a) конфиг не хранится в DARE и не задаётся
  `DARE_Init`; (b) `Get`/`Set` — тонкий форвард на
  `IDirectSound8::Get/SetSpeakerConfig`; (c) если действующая конфигурация —
  STEREO или HEADPHONE, reference-отображение даёт `[-90°,+90°]` независимо
  от geometry.
- Если проба в Task 2 покажет surround-конфигурацию — stereo-допущение порта
  помечается как неверное для этой системы (backlog, без изменения кода).

---

## 6. Воспроизводимость

```powershell
$od="I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin\llvm-objdump.exe"
$dare='I:\Games\Златогорье-2\dare.dll'
& $od -p $dare | Select-String ImageBase        # ImageBase 10000000
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x1000a3f0 --stop-address=0x1000a520 $dare
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x1000a2b0 --stop-address=0x1000a3c8 $dare
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x10002b80 --stop-address=0x10003018 $dare
```

Jump/byte-таблицы прочитаны из файла по `RVA = VA − 0x10000000`
(`.text` `RawPtr==VMA==0x1000`): `0x1000a3c8` (Set, 10×u32),
`0x1000a528` (Get, 6×u32), `0x1000a540` (geom, 5×u32),
`0x1000a554` (byte-map geometry−5). Строки — `.rdata`
`RawPtr==VMA==0x24000`.

---

## 7. Итог Task 1 / следующий шаг

- DARE `Get`/`Set`/`Init` декодированы полностью; RVA/таблицы/глобалы
  зафиксированы.
- Конфиг **не** хранится в DARE и **не** задаётся `DARE_Init`; эффективное
  значение — DirectSound-default (если хост не вызовет `SetSpeakerConfig`).
- Reference-отображение: STEREO/HEADPHONE → `[-90°,+90°]` независимо от
  geometry; дефолт в Wine = STEREO|WIDE.
- Следующее (Task 2): read-only 32-bit probe `LoadLibrary(dare.dll)` →
  `DARE_Init` → `DARE_GetSpeakerConfig` → напечатать `CONFIG`/`GEOMETRY`;
  это даёт фактическую конфигурацию этой системы для outcome A/B/C.

---

## 8. Task 2 — read-only проба (outcome A)

Инструмент: `tools/live/speaker_probe.cpp` (не входит в 64-bit CMake; собран
i686; `tools/live/speaker_probe.exe` git-ignored). Read-only: собственный
`LoadLibraryA("dare.dll")` → `_DARE_Init@16(0,44100,0,nullptr)` →
`_DARE_GetSpeakerConfig@4(&v)` → `_DARE_Free@0`. Без attach к игре, без
чтения/записи чужой памяти, без инъекций/DRM.

Сборка и запуск (из каталога игры, чтобы `dare.dll` был на пути поиска):

```powershell
I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin\i686-w64-mingw32-g++.exe `
    -std=c++20 -O2 -static tools/live/speaker_probe.cpp -o tools/live/speaker_probe.exe
Push-Location 'I:\Games\Златогорье-2'; I:\goldenland2dec\tools\live\speaker_probe.exe; Pop-Location
```

`dare.dll` SHA-256 совпал с §1 (`5060B2A6…D2D9A31`). Вывод стабилен на 3
прогонах (exit 0):

```text
speaker_config=0x00000008 dare_enum=8 config=stereo geometry=wide
```

Замечание: `_DARE_GetSpeakerConfig@4` возвращает **DARE-enum** (0..9;
`0xFFFFFFFF` = unknown), а не raw `DSSPEAKER` DWORD — дизассемблер §2.1
подтверждает `mov dword ptr [esi],8`. Поэтому `8` — это DARE-enum
STEREO+WIDE (§4), а не `DSSPEAKER_CONFIG` 8. Брифовая декодировка через
`DSSPEAKER_CONFIG`/`DSSPEAKER_GEOMETRY` дала бы «unknown»; проба исправлена
на декодирование DARE-enum.

**Outcome A.** Фактическая конфигурация этой системы — STEREO +
`DSSPEAKER_GEOMETRY_WIDE` (20°). По reference-семантике Wine/DirectSound
(§5.2) STEREO/HEADPHONE дают углы спикеров `[-90°,+90°]` независимо от
geometry. Т.е. stereo-геометрия `[-90°,+90°]`, принятая портом (P8-11
`partial`), **подтверждена** для этой системы; P8-B5 закрывается, P8-11
speaker-geometry повышается. Production-код не менялся.

Ограничение: проба снимает DARE-enum (`GetSpeakerConfig`), а не конкретные
углы из MS `dsound.dll` (`owner+0xb0`, §5.3). Geometry WIDE в
`DSSPEAKER`-поле не меняет stereo-углы; live-чтение `owner+0xb0` остаётся
опциональным.
