# P8-B7 — EAX reverb: evidence (Client)

Status: research (static). Scope of this file: Client-side call sites and
arguments for the no-op/active decision. Server/DARE/DSound sections are
separate tasks.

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
0x120BD499  call 0x120BF884           ; FUN_120BF884 (ChannelSetAttributes)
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
