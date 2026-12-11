# P8-B7 — EAX reverb: evidence (Client)

Status: completed (2026-12-11, D-126). Scope: Client call sites/arguments,
DARE property-set implementation, and a 32-bit read-only DirectSound capability
probe. Final outcome is **A — no-op on this system** (see the last section).

## Evidence baseline

| файл | SHA-256 | ImageBase | инструмент |
|---|---|---|---|
| `Client.dll` | `FBF213B4B820E767A529556D0F7E4D29EE2202E7E39C3E49043F49D55DAB5C16` | `0x12000000` | `llvm-objdump` + `.local/decomp/client/decompiled.c` |

`VA` ниже для `Client.dll`, `RVA = VA − 0x12000000`. Сверено с
`parity-audit-p8-2026-12-10.md` §0 (SHA/ImageBase совпадают).

## §Client — EAX call sites and parameters

### 1. `gv_sound_eax` gate

- Глобал-хэндл настройки: `[0x12106AFC]` (`DAT_12106AFC`), текущее значение —
  `[handl+0x8C]` (int). Регистрация: `0x120029EC push 0x1` (default `1`),
  `0x120029F3 call [eax+0x10]` (name `0x12122AE8` = `gv_sound_eax`),
  `0x120029F6 mov [0x12106AFC],eax`.
- Гейт в `FUN_120BD680` (RVA `0xBD680`): сначала проверка DARE-менеджера
  `0x120BD686 mov ecx,[0x12110F18]`; `0x120BD68C test ecx,ecx`;
  `0x120BD68E je 0x120BD795` (весь блок пропускается при `NULL`); затем
  `gv_sound_eax`: `0x120BD694 mov edx,[0x12106AFC]`; `0x120BD69A mov
  eax,[edx+0x8C]`; `0x120BD6A0 test eax,eax`; `0x120BD6A2 je 0x120BD6B7`
  (disabled branch).
- `FUN_120BD680` вызывается только из `FUN_120BE348` (RVA `0xBE348`);
  объект — `DAT_12110F14` (sound-scene manager, см. §3).
- Config: единственный ini в каталоге игры — `GoldenLand.ini`
  (`zlato.ini` отсутствует). В нём **нет** ключей `sound`/`eax` (grep пуст),
  поэтому действует статический default `gv_sound_eax = 1` (EAX включён).

### 2. `DARE_SetEAXParameters` call sites

Wrapper `FUN_120C1398` (RVA `0xC1398`, `ret 0x10`, 4 аргумента) →
`0x120C13A8 call 0x120D24F4` → `0x120D24F4 jmp [0x120F502C]`
(`DARE_SetEAXParameters@16`, slot 4 IAT). Порядок аргументов по формату DARE —
`DARE_SetEAXParameters(env, vol, decay, damp)`; wrapper прокидывает 1:1.

Call site A — gated, `FUN_120BD680`:

| ветка | инструкции | (env, vol, decay, damp) |
|---|---|---|
| enabled (`[eax+0x8C]!=0`) | `0x120BD6A4 push [ebx+0x18]`; `0x120BD6A7 push [ebx+0x14]`; `0x120BD6AA push [ebx+0x10]`; `0x120BD6AD push [ebx+0xc]`; `0x120BD6B0 call 0x120C1398` | `([+0xc], [+0x10], [+0x14], [+0x18])` |
| disabled (`==0`) | `0x120BD6B7 push [ebx+0x18]`; `0x120BD6BA push [ebx+0x14]`; `0x120BD6BD push 0`; `0x120BD6BF push 0`; `0x120BD6C1 call 0x120C1398` | `(0, 0, [+0x14], [+0x18])` |

Call site B — не гейтуется `gv_sound_eax`, но защищён проверкой
DARE-менеджера, `FUN_120BE348` (start path): `FUN_120BCD1C`
(listener update), затем `0x120BE371 mov ecx,[0x12110F18]`;
`0x120BE377 test ecx,ecx`; `0x120BE379 je 0x120BE38C` (пропуск при `NULL`);
после guard — `0x120BE37B push [ebx+0x18]`; `0x120BE37E push
[ebx+0x14]`; `0x120BE381 push [ebx+0x10]`; `0x120BE384 push [ebx+0xc]`;
`0x120BE387 call 0x120C1398` ⇒ `([+0xc], [+0x10], [+0x14], [+0x18])`.
`FUN_120BE348` затем зовёт `FUN_120BD680` (повторный, уже с гейтом
`gv_sound_eax`).

### 3. Источник аргументов `env/vol/decay/damp`

Объект — `DAT_12110F14` (`FUN_120BE6C4`, RVA `0xBE6C4`, size `0x88`),
создаётся в `FUN_120CAAC0` (`decompiled.c:132096 call FUN_120BE6C4`). Поля и их
значения из конструктора (`llvm-objdump`, адреса инструкций):

| поле | смысл (по порядку DARE) | default в ctor | инструкция |
|---|---|---|---|
| `+0xC` | `env` (int) | `0xFFFFFFFF` (−1) | `0x120BE717` |
| `+0x10` | `vol` (float) | `0xBF800000` (−1.0f) | `0x120BE71E` |
| `+0x14` | `decay` (float) | `0xBF800000` (−1.0f) | `0x120BE725` |
| `+0x18` | `damp` (float) | `0xBF800000` (−1.0f) | `0x120BE72C` |

Статически **не найдено** ни одной записи в `manager+0xC..+0x18` после
конструктора: все обращения к `DAT_12110F14` (`FUN_120BE348`,
`FUN_120BD680`, `FUN_120BCD1C`, `FUN_120BC5A4`, `FUN_120BDA3C`,
`FUN_120BD654`, `FUN_120BE250`, `FUN_120BDB84`, `FUN_120C1458`) читают
эти поля, но не пишут. Конфиг/уровневых ключей для них нет
(`llvm-strings`: только `gv_sound_eax`, `eax_factor`, `environment`;
`eax_factor` — per-source поле sound-shader `FUN_120BE808`, к
`SetEAXParameters` не относится). Следовательно фактическое значение
`env/vol/decay/damp` = ctor-сентинелы, а источник любых не-default
значений — **unverified** (runtime-путь записи не найден).

### 4. `ChannelSetEAXMix` per source

Wrapper `FUN_120BF7C4` (RVA `0xBF7C4`, `__thiscall`, `ret 0x8`) →
`0x120BF7F5 call 0x120D2470` → `0x120D2470 jmp [0x120F5080]`
(`DARE_ChannelSetEAXMix@8`). Сигнатура: `ChannelSetEAXMix(channel, mix)`.

Call site внутри `FUN_120BD02C` (RVA `0xBD02C`) на 3D/2D play-path:

```
0x120BD494  push 0                    ; ChannelSetAttributes(id, volume=0) path
0x120BD496  push [edx+esi]
0x120BD499  call 0x120BF884           ; FUN_120BF884 (context only; name unverified)
0x120BD49E  mov  ebp,[edi+4]          ; manager+0x4 = record array
0x120BD4A1  add  ebp,esi              ; + index*0x3C
0x120BD4A3  push [ebp+0x1C]           ; mix = record +0x1C (vol_a)
0x120BD4A6  push [ebp]                ; channel id = record +0x0
0x120BD4A9  mov  ecx,[0x12110F18]     ; DARE manager
0x120BD4AF  call 0x120BF7C4           ; ChannelSetEAXMix(id, vol_a)
```

- Record stride `0x3C`, массив `[manager+0x4]`, count `[manager+0x8]`.
- Аргумент mix — `record+0x1C` (`vol_a`); live `l1_1` (4 записи) даёт
  `vol_a = 1` для всех (`parity-audit-p8-2026-12-10.md` §P8-LIVE).
- Тот же `ChannelSetEAXMix` используется для sound-shader дескриптора
  (size `0x38`): `FUN_120C02A0` / `FUN_120C0358` передают `param_1[0xD]`
  (offset `+0x34`), напр. `0x120C02A0` (вне scope этого task'а).

### 5. Reproduce

```powershell
$od="I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin\llvm-objdump.exe"
$g="I:\Games\Златогорье-2"
Get-FileHash "$g\Client.dll" -Algorithm SHA256
& $od -p "$g\Client.dll" | Select-String ImageBase
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x120bd680 --stop-address=0x120bd700 "$g\Client.dll"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x120bd49e --stop-address=0x120bd4e0 "$g\Client.dll"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x120be378 --stop-address=0x120be390 "$g\Client.dll"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x120be6c4 --stop-address=0x120be765 "$g\Client.dll"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x120c1398 --stop-address=0x120c13b0 "$g\Client.dll"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x120bf7c4 --stop-address=0x120bf800 "$g\Client.dll"
Select-String -Path .local\decomp\client\decompiled.c -Pattern 'gv_sound_eax|FUN_120bd680|FUN_120be348|FUN_120bf7c4'
Get-Content "$g\GoldenLand.ini" | Select-String -Pattern 'sound|eax'
```

### 6. Client-side conclusion (facts only)

- EAX вызывается игрой: `gv_sound_eax` default `1`, гейт в `FUN_120BD680`
  (после проверки DARE-менеджера `[0x12110F18]!=0`), два вызова
  `DARE_SetEAXParameters` (`FUN_120BE348` — без гейта `gv_sound_eax`, но с
  guard `[0x12110F18]!=0`; `FUN_120BD680` — по гейту `gv_sound_eax`) и
  `ChannelSetEAXMix` на каждый источник.
- Аргументы `DARE_SetEAXParameters` берутся из полей sound-scene manager
  `DAT_12110F14` `+0xC/+0x10/+0x14/+0x18`; статически это ctor-сентинелы
  `(−1, −1.0f, −1.0f, −1.0f)` — заполнения из config/level нет (unverified,
  writer не найден).
- `ChannelSetEAXMix` получает `record+0x1C` (`vol_a`); live на `l1_1` = `1`.
- Трактовка сентинела `−1` в DARE (default/no-op) — сторона `dare.dll`,
  вне этого Client-таска.

---

## §DARE — `dare.dll`: property-set реализация

### Evidence baseline

| файл | SHA-256 | ImageBase | инструмент |
|---|---|---|---|
| `dare.dll` | `5060B2A671619744E09B3B1FEA9354BE023A89D8759F5083DF3BDAA20D2D9A31` | `0x10000000` | `llvm-objdump` + `llvm-readobj` |

`VA` ниже для `dare.dll`, `RVA = VA − 0x10000000`. Экспорты
(`llvm-readobj --coff-exports`):

| экспорт | RVA | VA | эпилог |
|---|---|---|---|
| `_DARE_SetEAXParameters@16` | `0x9900` | `0x10009900` | `ret 0x10` |
| `_DARE_ChannelSetEAXMix@8` | `0x9810` | `0x10009810` | `ret 0x8` |

### 1. GUID / IID (`.rdata`, file offset = RVA)

Секции (`llvm-readobj --sections`): `.rdata` `VirtualAddress=0x24000`,
`PointerToRawData=0x24000` ⇒ для этих адресов **file offset = RVA**.

| VA | RVA | raw 16 байт | GUID (LE) | роль |
|---|---|---|---|---|
| `0x10024290` | `0x24290` | `A8 A6 06 03 24 B2 D2 11 99 E5 00 00 E8 D8 C7 22` | `{0306A6A8-B224-11D2-99E5-0000E8D8C722}` | GUID1 — EAX listener-параметры |
| `0x100242A0` | `0x242A0` | `A7 A6 06 03 24 B2 D2 11 99 E5 00 00 E8 D8 C7 22` | `{0306A6A7-B224-11D2-99E5-0000E8D8C722}` | GUID2 — EAX mix канала |

Пара `{0306A6A8…}` / `{0306A6A7…}` совпадает с публичными GUID Creative EAX
(`DSPROPSETID_EAX_ListenerProperties` / `DSPROPSETID_EAX_BufferProperties`).
Имена макросов в окружении **не** подтверждены (в
`llvm-mingw/.../include/dsound.h` EAX-заголовка нет); идентификация — по значению
GUID, сырые байты выше.

Служебные IID из того же `.rdata` (`DARE_Init`), сверено с
`llvm-mingw/.../include/dsound.h:1277,96,90`:

| VA | GUID | имя |
|---|---|---|
| `0x10024240` | `{31EFAC30-515C-11D0-A9AA-00AA0061BE93}` | `IID_IKsPropertySet` |
| `0x10024250` | `{279AFA86-4981-11CE-A521-0020AF0BE560}` | `IID_IDirectSound3DBuffer` |
| `0x10024260` | `{279AFA84-4981-11CE-A521-0020AF0BE560}` | `IID_IDirectSound3DListener` |

### 2. Целевой объект и vtable-метод

Цепочка в `DARE_Init` (VA):

- `0x10002DAB call [ecx+0xC]` = `IDirectSound::CreateSoundBuffer` → буфер
  `[0x10161038]`; `dwFlags=(eax&0x10)|edi`, `edi=1`
  (`0x10002D7A..0x10002D9E`) — наличие `DSBCAPS_PRIMARYBUFFER` из этого
  фрагмента однозначно не доказывается (unverified).
- `0x10002E5B..0x10002E6D` — `QueryInterface([0x10161038],
  IID_IDirectSound3DListener)` → `[0x10161034]`.
- второй `CreateSoundBuffer` (`0x10002F2F`) → вторичный буфер `[0x1002F08C]`;
  `dwFlags=0x12` (`DSBCAPS_STATIC|DSBCAPS_CTRL3D`) либо `0x8012` при
  `[0x10162654]!=0` (`0x10002EFA..0x10002F04`), `dwBufferBytes=0x80`
  (`0x10002F1E`).
- `0x10002F3A..0x10002F4C` — `QueryInterface([0x1002F08C], IID_IDirectSound3DBuffer)`
  → `[0x1002F090]`.
- `0x10002F52..0x10002F64` — `QueryInterface([0x1002F090], IID_IKsPropertySet)`
  → `[0x101610E0]`.

Итог: `DARE_SetEAXParameters` работает с `[0x101610E0]` — это `IKsPropertySet`
от **вторичного 3D-буфера** `[0x1002F08C]`, а не от primary (QI-цепочка
`[0x1002F08C]` → `IID_IDirectSound3DBuffer` → `IID_IKsPropertySet`). Буфер
`[0x10161038]` используется для `IDirectSound3DListener`. (Уточнение к
формулировке «primary buffer» из брифа — см. Concerns в отчёте.)

`DARE_ChannelSetEAXMix` берёт объект из record-поля
`[0x1002F094 + (handle&0x3FF)*0x4C8]` (= `record+0x64`) и вызывает его
`[vtable+0x10]`.

Vtable `IKsPropertySet` (`dsound.h`: QI `0`, AddRef `4`, Release `8`,
Get `0xC`, Set `0x10`, QuerySupport `0x14`):

| метод | слот | подтверждение VA |
|---|---|---|
| `Set` | `+0x10` | `0x10009971`, `0x100099FD`, `0x10009A2B`, `0x10009A97`, `0x10009AC0`, `0x100098E5` |
| `Get` | `+0xC` | `0x10009B28`, `0x10009B52`, `0x10009B8A`, `0x10009BB0` (`DARE_GetEAXParameters`) |
| `QuerySupport` | `+0x14` | `0x10002F7E` (`DARE_Init`) |

### 3. `DARE_SetEAXParameters(A1:int, A2:float, A3:float, A4:float)`

Позиции аргументов (VA, после `push ecx`): A1=`[esp+8]` int, A2=`[esp+0xC]`
float, A3=`[esp+0x10]` float, A4=`[esp+0x14]` float. Лейблы
`env/vol/decay/damp` из §Client — интерпретация; в DARE они не подтверждены,
поэтому ниже нейтральные A1..A4.

- null-guard `[0x101610E0]==0` (`0x10009936`): `[0x10161078]=0x16`,
  возврат **0** (`eax` уже 0).
- `A1<0` (`0x10009956 jl 0x10009AA3`): `Set(GUID1, propID=0x2, pData=-10000
  (0xFFFFD8F0), cb=4)`, затем возврат **1**; остальные свойства не трогаются.
- `A1>=0`: `Set(GUID1, propID=0xB, pData=&A1, cb=4)`.
- `A2`: только при `0.0<=A2<=1.0` → `Set(GUID1, propID=0x2, int, cb=4)`:
  `A2==0`→`-10000`; `A2==1`→`0`; иначе `trunc(2000*log10(A2))`
  (`0x100099CC fldlg2`; `0x100099CE fld`; `0x100099D2 fyl2x` = log10(A2);
  `0x100099D4 fmul qword [0x10024170]=2000.0`; helper `0x1001A6C0` = `fistp`
  с усечением, `fldcw or ah,0xC`). Напр. `A2=0.5` → `-602` (≈−6 dB).
  Вне `[0,1]` prop 2 пропускается.
- `A3<0` (`0x10009A0F jne 0x10009A2E`) → prop 5 **пропускается**, исполнение
  продолжается на блок A4. Иначе `Set(GUID1, propID=0x5, pData=&A3, cb=4)`
  (сырые float-биты).
- `A4<0` (`0x10009A3D jne 0x10009AC3`) → возврат **1**. Иначе clamp к `[0.1, 2.0]`
  (`0x3DCCCCCD`/`0x40000000`, сравнения с double `0x10024198`=0.1 и
  `0x100241F0`=2.0) и `Set(GUID1, propID=0x6, pData=&clamped, cb=4)`;
  возврат **1**.
- HRESULT от `Set` **не проверяется**; не-null путь всегда возвращает `1`
  (`0x10009A9A`, `0x10009AC3`).

Константы: `0x100241B8`=0.0f, `0x100241F8`=1.0f, `0x100241EC`=-1.0f,
`0x100241E8`=10000.0f, `0x10024170`=2000.0 (double), `0x10024198`=0.1 (double),
`0x100241F0`=2.0 (double).

### 4. `DARE_ChannelSetEAXMix(handle:int, mix:float)`

- `handle & 0x0FFFFFFF` → record `[0x1002F030 + idx*0x4C8]`; старший ниббл
  должен быть `0x20000000` или `0x60000000`, иначе `[0x10161078]=0x5`,
  возврат **0** (`0x10009845..0x1000986C`).
- объект канала `[0x1002F094 + (handle&0x3FF)*0x4C8]` (=`record+0x64`); если
  `0` → `[0x10161078]=0x16`, возврат **0** (`0x1000987C..0x10009893`).
- `mix==-1.0f` (`0x100241EC`): ничего не пишет, возврат **1**
  (`0x10009896..0x100098A5`).
- иначе: `mix_db = trunc(mix*10000 - 10000)` (helper `0x1001A6C0`);
  кэш `record+0x4C0` = сырые биты `mix`; `Set(GUID2, propID=0x4,
  pData=&mix_db, cb=4)` на объекте канала; HRESULT **не проверяется**;
  возврат **1** (`0x100098A7..0x100098EE`).
- Record stride `0x4C8`; поля: `+0x00` — тип/state, `+0x64` — указатель
  объекта (`IKsPropertySet`), `+0x4C0` — кэш mix.

### 5. QuerySupport-проба (вход для Task 3)

`DARE_Init`, VA `0x10002F6A..0x10002F8F`:

```
mov  eax,[0x101610E0]      ; IKsPropertySet (вторичный 3D-буфер)
push 0x101610DC            ; pSupport
push 0x1                   ; dwPropID = 1
push 0x10024290            ; GUID1 (EAX listener set)
mov  edx,[eax]
push eax
call [edx+0x14]            ; IKsPropertySet::QuerySupport
test eax,eax ; jl error
mov  eax,[0x101610DC]
and  eax,0x3
cmp  al,0x3                ; нужны KSPROPERTY_SUPPORT_GET|SET
jne  fallback
```

При поддержке — `DARE_SetEAXParameters(-1, 0, 1.0f, 1.0f)`
(`0x10002F91..0x10002F9E`), иначе cleanup буферов. `dare.dll` **не содержит
software-фолбэка**: только `IKsPropertySet` Set/Get/QuerySupport; без поддержки
EAX просто не активируется. Гейт `QuerySupport(GUID1, propID=1)` — это
**точный** вход `DARE_Init`; `E_NOTIMPL` на этой системе возвращается на
уровне GUID (весь property set не реализован), поэтому id=1 падает так же, как
и остальные ID, и `Set` не вызывается.

### 6. Ошибки / HRESULT

- Глобал последней ошибки: `[0x10161078]` (`DARE_ErrorGetCode`, RVA `0x2B60`,
  `0x10002B6A mov eax,[0x10161078]`).
- Коды в этих двух экспортах: `0x5` (неверный handle), `0x16` (`this`/object NULL).
- Возвраты: `SetEAXParameters` — `0` только при `this==NULL`, иначе `1`;
  `ChannelSetEAXMix` — `0` при неверном handle/NULL object, иначе `1`.
- HRESULT от `Set` игнорируется в обеих функциях; в `DARE_Init` HRESULT
  `CreateSoundBuffer`/`QueryInterface`/`QuerySupport` проверяются (`jl`).

### 7. Reproduce

```powershell
$od="I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin\llvm-objdump.exe"
$ro="I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin\llvm-readobj.exe"
$g="I:\Games\Златогорье-2"
Get-FileHash "$g\dare.dll" -Algorithm SHA256
& $od -p "$g\dare.dll" | Select-String ImageBase
& $ro --sections "$g\dare.dll" | Select-String 'Name:|VirtualAddress|PointerToRawData'
& $ro --coff-exports "$g\dare.dll" | Select-String 'SetEAXParameters|ChannelSetEAXMix'
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x10009900 --stop-address=0x10009ad0 "$g\dare.dll"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x10009810 --stop-address=0x10009900 "$g\dare.dll"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x10002b80 --stop-address=0x10003018 "$g\dare.dll"
$b=[System.IO.File]::ReadAllBytes("$g\dare.dll")
0x24240,0x24250,0x24260,0x24290,0x242a0 | ForEach-Object { ($b[$_..($_+15)] | ForEach-Object { $_.ToString('X2') }) -join ' ' }
```

---

## §DSound — live capability probe (Task 3, 2026-12-11)

Read-only probe `tools/live/eax_probe.cpp` (32-bit, own DirectSound object). It
reproduces DARE's object graph: own `IDirectSound8` → `CreateSoundBuffer`
(secondary, `DSBCAPS_CTRL3D|DSBCAPS_STATIC`, PCM 44.1 kHz mono 16-bit, 4096 B) →
`QueryInterface(IID_IDirectSound3DBuffer)` → `QueryInterface(IID_IKsPropertySet)`
→ `QuerySupport` for the DARE property IDs. GUIDs are read at runtime from the
loaded `dare.dll` base + RVA `0x24290`/`0x242a0` (same `dare.dll` SHA-256 as the
§DARE baseline: `5060B2A6…D2D9A31`). It never attaches to `GoldenLand.exe`, never
reads/writes its memory, does not inject, and does not bypass DRM.

Probe fidelity deltas vs DARE do not affect the property-support result: the
secondary buffer is 4096 B here vs DARE's `0x80` (`0x10002F1E`),
`SetCooperativeLevel` is called without checking the result, and
`GUID3DAlgorithm` is left null. `QuerySupport` is a property-set/GUID-level query
and none of these change its answer.

Build (bundled i686 toolchain; `mmreg.h` is included explicitly because
`WIN32_LEAN_AND_MEAN` drops `WAVEFORMATEX`):

```powershell
I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin\i686-w64-mingw32-g++.exe `
    -std=c++20 -O2 -static tools/live/eax_probe.cpp `
    -o tools/live/eax_probe.exe -ldsound -lole32
```

Run with `dare.dll` on the DLL search path (game directory or a temp copy):

```text
QueryInterface(IDirectSound3DBuffer) hr=0x00000000
QueryInterface(IKsPropertySet) hr=0x00000000
guid1 id=1 hr=0x80004001 support=0x00000000 set=0 get=0
guid1 id=11 hr=0x80004001 support=0x00000000 set=0 get=0
guid1 id=2 hr=0x80004001 support=0x00000000 set=0 get=0
guid1 id=5 hr=0x80004001 support=0x00000000 set=0 get=0
guid1 id=6 hr=0x80004001 support=0x00000000 set=0 get=0
guid2 id=4 hr=0x80004001 support=0x00000000 set=0 get=0
```

Observation / outcome:

- Device creation, secondary 3D buffer creation, and both `QueryInterface` calls
  succeeded (`hr=0x00000000`). The `IKsPropertySet` object therefore exists on the
  secondary 3D buffer, exactly as DARE expects (§DARE.2).
- Every `QuerySupport` call returned `0x80004001` (`E_NOTIMPL`) with
  `support=0x00000000`, i.e. neither `KSPROPERTY_SUPPORT_GET` (bit 0) nor
  `KSPROPERTY_SUPPORT_SET` (bit 1) is offered for GUID1 (`1/0xB/2/5/6`) or GUID2
  (`4`). Because id=1 is the exact `DARE_Init` gate and `E_NOTIMPL` is
  GUID-level, id=1 fails identically to the rest.
- Per the outcome gate (SET unsupported for all DARE IDs), this is **Outcome A**:
  DirectSound on this system does not accept the DARE EAX property sets, so the
  original EAX path is a no-op here. This is consistent with §DARE.5: `DARE_Init`
  requires `(support & 0x3) == 0x3` and has no software fallback, so it would take
  the `QuerySupport`-failure cleanup branch and never call `SetEAXParameters`.
- Gate integrity: the probe did run (device + buffer + `IKsPropertySet` all
  created); the result is a definitive zero-support answer, not "unavailable".

Caveats: this characterizes the DirectSound implementation on the probe machine
only; a system with an EAX-capable driver could report `set=1` and would need the
separate B/C reverb spec. The probe remains read-only and does not confirm or deny
runtime behaviour by attaching to the game.

---

## Final outcome (Task 4, 2026-12-11) — Outcome A: no-op on this system

Decision **D-126**. Evidence baseline for the capability probe (32-bit
`dsound.dll` actually loaded by the 32-bit game):

| файл | SHA-256 | версия | путь |
|---|---|---|---|
| `dsound.dll` | `6B6220AF5A2B2A94FA8CC484CDFDE812412EBAB6C507976C4FA1F0C7BF9671B5` | `10.0.22000.2176` | `C:\Windows\SysWOW64\dsound.dll` |

Probe re-run 2026-12-11 (i686 `tools/live/eax_probe.cpp`, read-only, own
DirectSound object, `dare.dll` GUIDs read at runtime from RVA `0x24290`/`0x242a0`):

```text
QueryInterface(IDirectSound3DBuffer) hr=0x00000000
QueryInterface(IKsPropertySet) hr=0x00000000
guid1 id=1 hr=0x80004001 support=0x00000000 set=0 get=0
guid1 id=11 hr=0x80004001 support=0x00000000 set=0 get=0
guid1 id=2 hr=0x80004001 support=0x00000000 set=0 get=0
guid1 id=5 hr=0x80004001 support=0x00000000 set=0 get=0
guid1 id=6 hr=0x80004001 support=0x00000000 set=0 get=0
guid2 id=4 hr=0x80004001 support=0x00000000 set=0 get=0
```

- `hr=0x80004001` is `E_NOTIMPL`; `support=0` means neither
  `KSPROPERTY_SUPPORT_GET` (bit 0) nor `KSPROPERTY_SUPPORT_SET` (bit 1).
- `DARE_Init` (§DARE.5) requires `(support & 0x3) == 0x3` and has no software
  fallback, so on this `dsound.dll` the original takes the `QuerySupport`-failure
  cleanup branch and never applies EAX. Even if `Set` were attempted on the
  game path, DARE ignores its HRESULT (§DARE.3/§DARE.4), so no audible change
  would occur.
- **Verdict:** the original's EAX is a **no-op on this system**; the port keeps
  no EAX/reverb. P8-B7 closed (D-126). Caveat: this is a property-set
  capability result for this specific `dsound.dll`/driver; a build that reports
  `set=1` would require the separate B/C reverb spec.

### What was not checked

- No attach to / memory access of a running `GoldenLand.exe`; runtime behaviour
  is inferred from the static DARE code plus the capability probe, not captured
  live.
- No WASAPI loopback / audible A-B capture: support is definitively absent
  (`support=0`, `E_NOTIMPL`), so there is nothing to render; the **manual
  audible gate stays the user's** and is not claimed here.
- Only `QuerySupport` was exercised, not an actual `Set` call (the gate already
  fails before `Set` in `DARE_Init`).
- Other machines/drivers, older EAX-capable `dsound`/`DS3D` builds, and the
  server-side path are out of scope.
- The DARE sample-play/stream runtime path (`DARE_SampleLoad`/`Play`) was not
  run; the no-op conclusion gates it at `DARE_Init`.

### Reproduce

```powershell
$g='I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin\i686-w64-mingw32-g++.exe'
& $g -std=c++20 -O2 -static I:\goldenland2dec\tools\live\eax_probe.cpp `
  -o I:\goldenland2dec\tools\live\eax_probe.exe -ldsound -lole32
# run with dare.dll on the search path (e.g. the game directory; do not commit it)
Push-Location 'I:\Games\Златогорье-2'
I:\goldenland2dec\tools\live\eax_probe.exe
Pop-Location
Get-FileHash "$env:SystemRoot\SysWOW64\dsound.dll" -Algorithm SHA256
```
