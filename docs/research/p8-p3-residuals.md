# P8 P3 residual package — research

Дата: 2026-12-12. Спека: `docs/specs/2026-12-12-p8-p3-residuals-design.md`.

## 0. Файлы / ревизии

| Файл | SHA-256 | ImageBase |
|---|---|---|
| `Client.dll` | `FBF213B4B820E767A529556D0F7E4D29EE2202E7E39C3E49043F49D55DAB5C16` | `0x12000000` |
| `dare.dll` | `5060B2A671619744E09B3B1FEA9354BE023A89D8759F5083DF3BDAA20D2D9A31` | `0x10000000` |
| `dsound.dll` (`C:\Windows\SysWOW64`) | `6B6220AF5A2B2A94FA8CC484CDFDE812412EBAB6C507976C4FA1F0C7BF9671B5` | `0x51080000` |

Инструменты: `llvm-objdump -d --x86-asm-syntax=intel --no-show-raw-insn`,
`llvm-objdump -p/-s/-h`, `llvm-strings -t x`, `Get-FileHash`; PE-таблица импорта
разобрана побайтно (RVA→file offset по секциям). `RVA = VA − ImageBase`.

## B4 — MusicHandleEvents

### Идентификация импорта и thunk

- `llvm-objdump -p Client.dll`: `_DARE_MusicHandleEvents@0` из `Dare.dll`
  (номер записи 46).
- PE IAT: дескриптор `Dare.dll` — `OriginalFirstThunk = 0x000F6298`,
  `FirstThunk = 0x000F501C`. INT idx 0 → IAT VA `0x120F501C` =
  `_DARE_MusicHandleEvents@0` (все 31 Dare-слота перечислены в §B4-k).
- Thunk `0x120D250C`: `ff 25 1c 50 0f 12  jmp dword ptr [0x120F501C]`.
  Спека указывала `0x120D250E`, но начало инструкции — `0x120D250C`;
  `0x120D250E` — середина опкода `ff 25`, ссылок на `0x120D250E` нет.

### Путь вызова (Outcome B)

Цепочка подтверждена дизассемблером и сырыми байтами:

1. `0x120C99D8` — WndProc: switch по `msg` (`0x3 / 0x10 / 0x20 / 0x24 /
   0x100 / 0x102 / 0x203 / 0x206 / 0x8001`). Устанавливается как оконная
   процедура: `0x12026289: mov dword ptr [ebp+0x4780], 0x120C99D8`.
2. В ветке `msg == 0x8001` (`0x120C99ED: cmp edi,0x8001; je 0x120C9BDA`):

   ```
   120c9bda: 8b 0d 18 0f 11 12   mov  ecx, dword ptr [0x12110f18]
   120c9be0: 85 c9                test ecx, ecx
   120c9be2: 0f 84 99 fe ff ff    je   0x120c9a81
   120c9be8: e8 07 78 ff ff      call 0x120c13f4
   120c9bed: e9 8f fe ff ff      jmp  0x120c9a81
   ```

3. `0x120C13F4` — обёртка (Ghidra: `/* rva=0xc13f4 size=5 callers=0 */`
   `/* thunk: skipped */`): `e9 13 11 01 00  jmp 0x120D250C`.
4. `0x120D250C` → `jmp dword ptr [0x120F501C]` → `DARE_MusicHandleEvents`.

Итог: `DARE_MusicHandleEvents` **вызывается** игрой при оконном сообщении
`0x8001` (`WM_APP+1`) через обёртку `0x120C13F4`. Это не мёртвый импорт.

### Data-ссылки

`objdump -s -j .rdata -j .data -j .data1` по шаблонам `1c 50 0f 12`
(указатель на IAT) и `0c 25 0d 12` (указатель на thunk) — **не найдено**.
Указателей/таблиц/vtable на IAT или thunk нет; вызов идёт только как
`E8 call` → обёртка → `E9 jmp` → `jmp [IAT]`.

### Host / Server

- `GoldenLand.exe` (`objdump -d`): ссылок на `0x120D250E`/`0x120F501C` нет;
  `objdump -p` — импорта `Dare.dll`/`MusicHandleEvents` нет; строк нет.
- `Server.dll` (`llvm-strings -t x`): строк `MusicHandleEvents` нет.
  ⇒ импорт и вызов — только в `Client.dll`.

### B4-k. Калибровка по другим DARE-импортам

Соседние Dare-thunk'и вызываются так же напрямую или через аналогичные
обёртки (это доказывает, что паттерн MusicHandleEvents — нормальный,
а не аномалия):

| thunk | IAT | имя | call-site |
|---|---|---|---|
| `0x120D24E8` | `0x120F5034` | `SampleLoad@24` | `0x120C103D` |
| `0x120D24EE` | `0x120F5030` | `StreamCreateFile@20` | `0x120C116B`, `0x120C1208` |
| `0x120D24F4` | `0x120F502C` | `SetEAXParameters@16` | обёртка `0x120C13A8` |
| `0x120D24FA` | `0x120F5028` | `Set3DFactors@12` | обёртка `0x120C13BC` |
| `0x120D2500` | `0x120F5024` | `Set3DPosition@16` | обёртка `0x120C13D5` |
| `0x120D2506` | `0x120F5020` | `GetInfo@4` | обёртка `0x120C13EC` (из `0x120C9DBD`, тот же WndProc) |
| `0x120D250C` | `0x120F501C` | `MusicHandleEvents@0` | обёртка `0x120C13F4` (из `0x120C9BE8`, тот же WndProc) |

Обёртки `0x120C1398 / 0x120C13B0 / 0x120C13C4 / 0x120C13E8` также имеют
call-site'ы: `0x120BD6B0`, `0x120BD6C1`, `0x120BE387`; `0x120BCD8E`,
`0x120BCDF8`; `0x120BCE2F`; `0x120C9DBD`.

Полная таблица IAT `Dare.dll` (idx → VA → имя), снятая побайтным разбором PE:

```
idx  0 0x120f501c MusicHandleEvents    idx 16 0x120f505c StreamPlay
idx  1 0x120f5020 GetInfo              idx 17 0x120f5060 SamplePlayEx
idx  2 0x120f5024 Set3DPosition        idx 18 0x120f5064 SamplePlay3DEx
idx  3 0x120f5028 Set3DFactors         idx 19 0x120f5068 SampleGetInfo
idx  4 0x120f502c SetEAXParameters     idx 20 0x120f506c ChannelStop
idx  5 0x120f5030 StreamCreateFile     idx 21 0x120f5070 CDInit
idx  6 0x120f5034 SampleLoad           idx 22 0x120f5074 ChannelSetAttributes
idx  7 0x120f5038 SampleFree           idx 23 0x120f5078 ChannelGetAttributes
idx  8 0x120f503c Start                idx 24 0x120f507c ChannelIsActive
idx  9 0x120f5040 Init                 idx 25 0x120f5080 ChannelSetEAXMix
idx 10 0x120f5044 Free                 idx 26 0x120f5084 ChannelSet3DPosition
idx 11 0x120f5048 Stop                 idx 27 0x120f5088 Apply3D
idx 12 0x120f504c CDFree               idx 28 0x120f508c ChannelSet3DAttributes
idx 13 0x120f5050 MusicFree            idx 29 0x120f5090 SampleSetVAMParams
idx 14 0x120f5054 MusicStop            idx 30 0x120f5094 StreamFree
idx 15 0x120f5058 Get3DPosition
```

### Outcome

**B — вызывается косвенно.** Путь: WndProc `0x120C99D8` (`msg == 0x8001`)
→ `call 0x120C13F4` → `jmp 0x120D250C` → `jmp [0x120F501C]` =
`DARE_MusicHandleEvents`.

Вывод «мёртвый импорт» (Outcome A из брифа) **не подтверждён**: бриф искал
только адреса thunk/IAT (`0x120D250E`/`0x120F501C`), а реальный вызов идёт
через обёртку `0x120C13F4`, на которую эти адреса не указывают. Прямого
`E8`-вызова на сам thunk действительно нет, но это не значит «не вызывается».

Замечания / остаток:

- Точный отправитель оконного сообщения `0x8001` (`PostMessage`/`SendMessage`)
  в `Client.dll` не локализован. В `dare.dll` рядом с `DARE_MusicHandleEvents`
  (`0x10009EC0`) есть `push 0x8001` в `DARE_MusicPrepare` (`0x10009E60`) —
  только корреляция, не доказанный источник сообщения.
- Нужно ли порту поведенческое соответствие — отдельная задача; в рамках B4
  код порта не меняется.

## B6 — DARE extra arguments

Инструмент: `llvm-objdump -d --x86-asm-syntax=intel --no-show-raw-insn`, `llvm-strings -t x`.
`dare.dll` SHA-256 `5060B2A671619744E09B3B1FEA9354BE023A89D8759F5083DF3BDAA20D2D9A31`
(совпадает с §0), ImageBase `0x10000000`; `Client.dll`
`FBF213B4B820E767A529556D0F7E4D29EE2202E7E39C3E49043F49D55DAB5C16`, ImageBase
`0x12000000`. Экспорты `_DARE_*` — `__stdcall`: args 1..N в стеке по адресам
`[esp+4], [esp+8], …`, `ECX` как `this` не используется.

### `_DARE_SamplePlay3DEx@32` (`0x10005570`, `ret 0x20` = 8 args)

Формат `0x10026758`: `DARE_SamplePlay3DEx( handle = 0x%08x, volume = %d, loop = %d )`.
Пролог: `0x10005570 mov eax,[esp+0x20]` (a8), `0x10005574 mov ecx,[esp+0x1c]`
(a7), `0x10005582 mov edi,[esp+0xc4]` (a1, после `sub esp,0xb0`+4 push), затем
`push a8; push a7; push a1; push fmt` ⇒ печатаются handle=a1, volume=a7, loop=a8
(совпадает с ожиданием брифа).

**Гипотеза «args 2..6 не используются» опровергнута.** После установления
базового `esp = E-0xc0` (баланс printf-вариантов сходится на `0x10005855
add esp,0x18`) слоты args читаются прямо в теле (`esp+0xc4`=a1 … `esp+0xe0`=a8):

- a8 `+0xe0` (loop) — `0x100059BA mov ebp,[esp+0xe0]`; `-1`→дефолт
  `(flags>>2)&1`; `ebp&1`⇒`or [ebx+0x1002f4c4],0x4` (`0x100059DD`).
- a7 `+0xdc` (volume) — `0x10005986 mov eax,[esp+0xdc]`; `<0`→дефолт, иначе
  `[sample+0x1002f4bc]=a7`; конвертация `call 0x10001350` → `SetVolume`
  (`buffer vtable+0x3c`, `0x100059B7`).
- a6 `+0xd8` — `0x10005932 mov eax,[esp+0xd8]`; `-1`→дефолт `[esp+0x84]`, иначе
  range-check `100..0x186A0` (иначе error `0x19`) → `SetFrequency`
  (`buffer vtable+0x44`, `0x10005954`/`0x10005983`) ⇒ **частота (Hz)**.
- a5 `+0xd4` — `0x10005925 imul ecx,[esp+0xd4]`, где
  `ecx=(WAVEFORMATEX.nAvgBytesPerSec & 0xffff)` (из `GetFormat`,
  `buffer vtable+0x14`); результат → `SetCurrentPosition`
  (`buffer vtable+0x34`, `0x1000592F`) ⇒ **стартовое смещение**.

Буферный объект `[sample+0x1002f08c]` — сырой `IDirectSoundBuffer`: слоты
`GetFormat 0x14 / SetCurrentPosition 0x34 / SetVolume 0x3c / SetFrequency 0x44`
совпадают побайтно, поэтому a5/a6/a7/a8 надёжны.

- a2 `+0xc8`, a3 `+0xcc`, a4 `+0xd0` — каждый разыменовывается как указатель на
  3 float `{x,y,z}` и (если не NULL; NULL→`0,0,0`) передаётся в сеттер 3D-буфера
  образца `[sample+0x1002f090]` с `apply=1`:
  - a2 → `vtable+0x4c` (`0x10005882`, ветка `0x10005865`);
  - a3 → `vtable+0x38` (`0x100058B4`, ветка `0x10005897`);
  - a4 → `vtable+0x50` (`0x100058E9`, ветка `0x100058CC`).
  Те же 3 указателя Client передаёт в `_DARE_ChannelSet3DPosition@16`
  (`0x10008F20`; args `[esp+0x1c/20/24]`, тоже разыменование `+0/+4/+8`), где
  пары с getter'ами `+0x28 / +0x14 / +0x2c`. Объект 3D-буфера — **обёртка DARE**
  (сеттер `+0x50` с 5 аргументами не существует у `IDirectSound3DBuffer`:
  его vtable кончается на `SetVelocity 0x4c`, без `Restore`), поэтому точная
  DS3D-роль a2/a3/a4 (позиция/скорость/ориентация) **не установлена** — только
  «три 3-вектора».

Итог a1..a8: `handle, vec3*, vec3*, vec3*, start_offset, frequency, volume, loop`.
Args 2..6 **задействованы** (не reserved/unused). Непроверено: конкретная
3D-свойство у a2/a3/a4 и трактовка a5 как «секунды» (выведена из
`nAvgBytesPerSec × a5`, прямых подтверждений нет).

### `_DARE_StreamPlay@16` (`0x10007340`, `ret 0x10` = 4 args)

Формат `0x10026A1C`: `DARE_StreamPlay( handle = 0x%08x, flush = %d, flags = 0x%08x )`.
Пролог: `mov ebx,[E+0xc]`(a3/flags), `mov esi,[E+4]`(a1/handle), `mov edi,[E+8]`(a2/flush);
`push a3; a2; a1; fmt` ⇒ handle=a1, flush=a2, flags=a3. 4-й аргумент в формат не входит.

a2 (flush) — `0x10007469 cmp edi,0`: если ≠0, сброс буфера `[chan+0x1002f0b8]=0`,
`[chan+0x1002f0b4]=1`. a3 (flags) — `0x100074BA test byte [esp+0x1c4],4`
(=arg3): бит `0x4` = loop (`MusicSetLoop(1)` `0x10007387`/`0x100073B2`).

**a4 = volume.** `0x10007930 push 0` (сдвиг esp), затем `0x10007932
mov eax,[esp+0x1cc]` = `[E+0x10]` = a4; `<0`→дефолт `0x64` (100); конвертация
`call 0x10001350` → `SetVolume` (`buffer vtable+0x3c`, `0x10007954`). Подтверждено
порядком push в Client (ниже).

### Client call-sites / push order

- `_DARE_SamplePlay3DEx@32`: thunk `0x120D249A` = `jmp [0x120F5064]` (IAT idx 18).
  Caller — `this`-метод `0x120BF928` (rva `0xBF928`, 8 callers), ветки
  `0x120BF9BF` и `0x120BFA42`: 8 push — `ebp`(=a8/param_9), затем слоты
  `[esp+0x6c]…[esp+0x58]` (a7..a2 = `param_7..param_2`), затем handle(a1).
  Декомпилятор (`client/decompiled.c:125207`): `SamplePlay3DEx(handle,
  param_2..param_7, param_9)`; `param_2..4` также уходят в
  `ChannelSet3DPosition(chan, param_2..4)` ⇒ 3× `{x,y,z}`-указателя.
- `_DARE_StreamPlay@16`: thunk `0x120D24A6` = `jmp [0x120F505C]` (IAT idx 16).
  Call-site `0x120BFABE..D0`: `push [esp+0x6c]`(vol), `push ebx`(flags=4|0),
  `push 1`(flush), `push handle`, `call 0x120D24A6` ⇒ порядок
  `handle, 1, flags, vol` ⇒ **a4 = volume** (vol = `param_7`, тот же, что
  a7 SamplePlay3DEx).

### Outcome

Доп. аргументы **названы**: `SamplePlay3DEx = (handle, vec3*, vec3*, vec3*,
start_offset, frequency, volume, loop)`, `StreamPlay = (handle, flush, flags,
volume)`. Семантического пробела в порте нет (P8-10 закрыт по B6). Непроверено
(честно): точная DS3D-роль a2/a3/a4 (три вектора подтверждены, привязка к
позиции/скорости/ориентации — нет) и трактовка a5 как «секунды».

## B10 — group `+0x38` data sweep

- Тест: `tests/assets/test_audio_real.cpp` — `audio real: campaign levels
  ambient groups sweep`; `GameVfs` + `parse_lvl` по всем `levels/lvl/*.lvl`
  (`--success`, 2026-12-12).
- Результат: `levels=175 with_groups=2` (данные, вывод):
  - `levels/lvl/l12_1.lvl` — `group=1`
  - `levels/lvl/l1_2.lvl` — `group=1`
- Outcome: **B — группы используются в кампании** (2 из 175 уровней, `d=1`).
  `Ambience` не моделирует `+0x38`; финальный `CHECK` зафиксирован как
  регрессионное значение `levels_with_groups == 2` (не падающее —
  `1 | 1 passed | 354/354`).
- Follow-up: **P8-B10b** — group scheduler (один участник за проход +
  отсечка 60000 ms), заведён в `docs/STATUS.md` Open Questions. Код
  `Ambience` в этой задаче не менялся.

## B11 — gv_sound_speak_vol

- Регистратор `0x120029A7–0x12002A0E`: `gv_sound_speak_vol` (`0x12122AC0`,
  default 100) → global `0x12106B04`. Подтверждено дизассемблером:
  `0x120029c2 push 0x64`; `0x120029c4 push 0x12122ac0` (`llvm-strings`:
  `gv_sound_speak_vol` = VA `0x12122ac0`); `0x120029cc mov dword ptr
  [0x12106b04], eax`.
- Dialog path `0x120A12B5..0x120A1353`: `0x120a12ed mov edx,[0x12106b04]`;
  `0x120a1320 push dword ptr [edx+0x8c]` → volume-аргумент `DARE`
  play-wrapper `0x120bf928` (по B6 — `SamplePlay3DEx`, a7 = volume);
  channel attributes `0x120a1338 push 0x64` (fixed 100).
- Порядок push на call-site (`0x120a131d..0x120a132d`): `ebx`, `-0x65`
  (frequency<0 → default), `[edx+0x8c]` (volume), `-1` (start offset
  default), `ebx`×3 (vec3=NULL), `ebp`, `eax`; `0x120a132d call
  0x120bf928`. Значение `speak_vol` идёт именно в слот volume.
- Outcome: **A — speak_vol масштабирует диалоговую озвучку** (percent
  0..100); порт передаёт `speak_vol/100` как gain клипа в
  `play_sound_effect` (`tools/glgame/main.cpp`). `--master-volume`
  остаётся глобальным в `Mixer`, не дублируется.
