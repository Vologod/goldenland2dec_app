# Parity audit P8 (audio) — 2026-12-10

Статус: completed (2026-12-10, D-124); updated 2026-12-11 (P8-B9/D-127; P8-B5/D-130; P8-B12/D-125; P8-B3/D-131; P8-B17/D-132). Метод: static + data + live + port + manual (D-124).
Источники: Client.dll / Server.dll / GoldenLand.exe / dare.dll / dsound.dll.

## Summary

Первый срез программы полной ре-верификации (D-124). Проведён аудит
P8-1…P8-15 статикой (`Client.dll`/`Server.dll`/`GoldenLand.exe`/`dare.dll`/
`dsound.dll`), реальными данными (`l1_1`) и read-only live (`--audio-scan`,
PID 20272); статусы выставлены по evidence (не все `verified`). Итог по 15
пунктам: **`verified` 12** (P8-1/2/3/4/5/6/7/8/9/10/11/12; P8-7 upgraded
2026-12-11, D-131, port equivalent via P8-B17/D-132), **`partial` 2**
(P8-13/15), **`unverified` 1** (P8-14 — manual audible gates `open`, pass
пользователя нет).

Live-факты, расходившиеся с портом (не исправлялись в аудите — закрывались
отдельными backlog-задачами): `camera_mode=2`, listener `z=30`, front `(0,0,-1)`,
top `(0,-1,0)` (**P8-B12**, закрыт D-125: порт передаёт mode 2); `mech +0x2C`(a)=0 live ≠ SENV/prior live `25`
(**P8-B14**, Client load-time zeroing for `c&0x80` at `0x120BE05D`; порт отклонялся — закрыто P8-B16/D-129); EAX-реверб используется игрой
(`gv_sound_eax=1` default), порт не моделирует (**P8-B7**); distance
`min/d` (rolloff=1) vs общая формула (**P8-B8**); нет Android lifecycle
(**P8-15/P9**). Приоритизированный backlog и приёмка — `docs/STATUS.md`
(раздел «P8 audit backlog»). `P8-B1` закрыт live-захватом; `P8-B13` в
исходном отчёте не определён (номерной пропуск, не выдумывается).

Speaker-geometry closure (не расхождение): DS3D speaker config этой системы —
stereo/wide (read-only DARE 32-bit probe, 3 прогона, exit 0), что подтверждает
`[-90°,+90°]`-assumption P8-11 (**P8-B5**, закрыт 2026-12-11, D-130).

## 0. Evidence baseline

| файл | SHA-256 | ImageBase | версия/инструмент |
|---|---|---|---|
| `Client.dll` | `FBF213B4B820E767A529556D0F7E4D29EE2202E7E39C3E49043F49D55DAB5C16` | `0x12000000` | llvm-objdump / Ghidra |
| `Server.dll` | `418E256063748F2E90DB35AE7C6ABE6EAC401FB86908CB5F27EBF565A21CC837` | `0x14000000` | llvm-objdump / Ghidra |
| `GoldenLand.exe` | `7854019E6C0A6C2BFDE6425C5799AFCA654D174A31CDAA7A624C3E17842109FF` | `0x00400000` | llvm-objdump |
| `dare.dll` | `5060B2A671619744E09B3B1FEA9354BE023A89D8759F5083DF3BDAA20D2D9A31` | `0x10000000` | llvm-objdump |
| `dsound.dll` | `6B6220AF5A2B2A94FA8CC484CDFDE812412EBAB6C507976C4FA1F0C7BF9671B5` | `0x51080000` | Ghidra / llvm-objdump |

Примечание: `dsound.dll` отсутствует в каталоге игры; хэш и ImageBase сняты с
`C:\Windows\SysWOW64\dsound.dll` (32-bit). Хэш `GoldenLand.exe` сверен в Task 1.

## 1. Claim inventory

| ID | Пункт | Ожидаемый источник | Статус | Evidence | Backlog |
|---|---|---|---|---|---|
| P8-1 | Client imports/calls DARE | Client.dll | verified | ImageBase `0x12000000`; `Dare.dll` IAT FirstThunk RVA `0xF501C`, 31 импортов; thunks `0x120D2458`–`0x120D250C`; `DARE_Init` `0x120C0685`/`0x120C06CA`, `DARE_Start` `0x120C06AC` (§2.1) | - |
| P8-2 | `D_PlaySound` + dialog voice | Client.dll | verified | Server ID→handler `0x1000007`→`0x1403FCEC` (`0x14042592`–`0x140425A2`); strip ext `0x140435AF`; Client `sounds\dialogs\%s.wav` `0x120A12B6` → load `0x120BFBA4` → play `0x120BF928` (§2.2) | ID-бинд живёт в `Server.dll`, не в Client |
| P8-3 | Audio path resolver | Client.dll | verified | `0x120BEF2C`: срез `.<ext>` `0x120BEF7C`, порядок `.wav`(`0x121320A0`)→`.ogg`(`0x121320A8`), пустой сентинел `0x12122710`, VFS-exists `0x120BEFDF` (§2.3) | - |
| P8-4 | `gv_sound_*` slots/defaults | Server/Client/config | verified | `0x120029A7`–`0x12002A0E`: effect=100→`0x12106B08`, speak=100→`0x12106B04`, music=35→`0x12106B00`, eax=1→`0x12106AFC`, fading=300→`0x12106AF8` (§2.4) | server-дубль не разбирался заново |
| P8-5 | `BLK_SENV` 48B→0x3c | GoldenLand.exe + live | verified | `BLK_SENV` file `0x51CA8`/RVA `0x84CA8`/VA `0x484CA8`; xref `0x4272AA`; ветка `0x4272CD` — virtual-call на `[0x46D864]` (BSS) (§2.5); live `l1_1`: 4 записи совпадают с SENV по `x,y,z,radius,vol_a,vol_b,field6/7,b,c,d` (§P8-LIVE) | тело парсера разрешено 2026-12-11 (D-133): `[0x46D864]`→`0x03E18BE8`→vtable `0x12131E70`→slot0 `Client.dll 0x120BDBC0`; `48B→0x3C` подтверждён disasm+live, P8-B2 закрыт. `mech a` live `0` = Client zeroing `0x120BE05D` для `c&0x80` — P8-B14/B16 закрыты 2026-12-11 (D-129) |
| P8-6 | Listener/camera mode/orientation | Client.dll + live | verified | `0x120BCD1C`: mode `+0x34`; cells `+0x38/+0x3C`→`+0x44/+0x48`; `+0x4C` z=1.5 (mode 0/1) / `[+0x40]`=30 (mode 2); front `+0x50..+0x58`; top `+0x5C..+0x64`; `Set3DFactors(-1,1,1)` `0x120BCD8E`; `Set3DPosition`+`Apply3D` `0x120BCE2F` (§2.6); **live `l1_1` = mode 2: z=30, front `(0,0,-1)`, top `(0,-1,0)`** (§P8-LIVE) | порт передаёт mode 2 (z=30, front `(0,0,-1)`, top `(0,-1,0)`) — P8-B12 закрыт (D-125) |
| P8-7 | Music/day-night resources | Client.dll + data | verified | `StreamCreateFile@20` `[0x120F5030]` @`0x120C116B`/`0x120C1208`; `SampleLoad@24` @`0x120C103D` (day/night loops are **samples**, loader type 0); `StreamPlay@16` @`0x120BFAD0` (flags=4 для music-wrapper `0x120BF240`); `MusicStop/Free` `0x120C04FB`/`0x120C0500`; day/night factor `FUN_120afcac`, continuous `f`/`1-f`, 1000 ms fades (§2.7; research `p8b3-daynight-policy.md`) | Порт эквивалентен: два loop sample-клипа, `ambient_vol*f`/`*(1-f)` каждый тик, 1000 ms, без `>=0.5` — P8-B17 закрыт (D-132); residual unverified: точный day/night path resource и host→Client clock sync; `MusicHandleEvents` импортирован, прямого `E8`-вызова нет (P8-B4) |
| P8-8 | Scheduler a,b/flags/timers/group | Client.dll + live | verified | `0x120BC5A4`: now/prev `+0x74/+0x78` (`timeGetTime` `0x120BC5BD`), stride `0x3C`, next `+0x04`; flags `+0x34` `0x1/0x2/0x4/0x8/0x40/0x80/0x100` (§2.8); interval `+0x2C/+0x30`; group `+0x38`; live `l1_1` a/b/c/d = `0/40/0x80/0`,`14/43/0x8/0`,`14/31/0x8/0`,`12/31/0x8/0` (§P8-LIVE) | биты `+0x34` сведены 2026-12-11 (P8-B9, D-127): `0x1` night-only, `0x2` day-only, `0x4` random position, `0x8` random interval, `0x40` 2D, `0x80` loop, `0x100` VAM/mono; live/port совпали; group `+0x38` — P8-B10; `mech a` live `0` = Client load-time zeroing `0x120BE05D` (не runtime mutation) — P8-B14/B16 закрыты 2026-12-11 (D-129: порт обнуляет loop `interval_min/span`) |
| P8-9 | `vol_a` EAX, `cfg`, effect volume | Client.dll + live | verified | `cfg=[0x12106B08]+0x8C` `0x120BC62B`/`0x120BCFAB`; `vol_b +0x20` × effect `0x120BCFAB`; `vol_a +0x1C`→`ChannelSetEAXMix` `0x120BD4A3`–`0x120BD4AF` (§2.9); live `effect_volume=100` (§P8-LIVE) | семантика EAX-аргумента из имени импорта |
| P8-10 | DARE 3D API mapping/args | Client.dll + dare.dll | verified | format-строки `dare.dll` + дизасм: `Set3DFactors(distf,rollf,doppf)` `0x100267D4` (негатив skip, `0x100241B8`=0.0); `ChannelSet3DAttributes(handle,mode,min,max,iangle,oangle,outvol)` `0x10026C74` → `+0x4d0..+0x4e4`; `Apply3D`→CommitDeferredSettings (listener vt `+0x44`); Client `0x120BD4D7..EE` mode=0,min/max=`+0x24/+0x28`,360,360,100; `SamplePlay3DEx@32` `0x120BF9BF/A42`, `StreamPlay@16` `0x120BFAD0` (§2.10) | семантика доп. аргументов StreamPlay(a3)/SamplePlay3DEx (P8-B6) |
| P8-11 | DS3D distance/pan | dsound.dll | verified | fresh Ghidra+objdump на SHA `6B62…1B5`: distance `FUN_510a5ec0` `min/(min+rolloff(d−min))`, `d≤min→1`, `d>max`→clamp+флаг/mute; `sqrt`=`√(x²+y²+z²)`; pan `FUN_510a610e` `atan2(+0xfc,+0x104)`+near `r<2.5`,`w=r/5+0.5`,2 прохода; tan-law `FUN_510a656d`; константы 602.06/301.03/π/2/1e-5/2.5/5.0/0.5 сверены из памяти (§2.11) | stereo `[−90,+90]` confirmed (P8-B5/D-130: DARE enum 8 = STEREO\|WIDE, probe 3×); world→listener mapping — derivation (live `l1_1` mode 2: front `(0,0,-1)`, top `(0,-1,0)`, §P8-LIVE) |
| P8-12 | EAX/occlusion/doppler/cone | Client/dare/Server | verified | EAX used: `SetEAXParameters@16` `0x120BD6B0` (gated `gv_sound_eax`→`cfg+0x8C`)+`0x120BE387`; `ChannelSetEAXMix@8` `0x120BD4AF`. Cone used: iangle=oangle=360, outvol=100 `0x120BD4EE`. Occlusion/obstruction/Set3DAlgorithm/SetSpeakerConfig — НЕ импортируются, нет строк → not used. Doppler: нет velocity/doppler-сеттеров; doppf=1 идёт в SetDistanceFactor (quirk) (§2.12) | порт: EAX-реверб не моделируется (P8-B7); distance = `min/d` вместо общей формулы (P8-B8) |
| P8-13 | Port implementation/tests | src/audio, glgame | partial | Маппинг 1:1 ниже (§6), покрытие тестами — в таблице §6.1; из 12: **8 полных/эквивалентных** (P8-1 — заменён SDL2, P8-2/3/5/6/7/8/10), **3 partial** (P8-4/9/11), **1 gap** (P8-12, EAX-реверб); P8-7 теперь эквивалентен (P8-B17/D-132); camera mode 2 смоделирован (P8-B12/D-125); loop `a` отклонение (P8-B14) закрыто фиксом P8-B16 | P8-B10 (группы), P8-B7 (EAX no-op), P8-B8 (rolloff), P8-B11 (speak_vol); P8-B17 закрыт — P8-B3 закрыт (D-132); P8-B12/P8-B14/P8-B16 закрыты (D-125/D-129) |
| P8-14 | Manual audible gates | user | unverified | P8a–P8d: STATUS явного пользовательского pass не содержит → все `open` (§7); manual-гейт не подтверждён агентом | - |
| P8-15 | Android audio readiness | port | partial | SDL2-бэкенд есть (`audio_device.cpp:49`); open-once + no lifecycle (§8) | P9 backlog: pause/resume, reopen, focus (§8.2) |

## 2. P8-1..P8-9 details (Task 2, static re-derivation)

> Frozen 2026-12-10 snapshot of the §2 table; see 2026-12-12 closure (`p8-p3-residuals.md`, `STATUS.md`).

Все VA ниже для `Client.dll` при `ImageBase=0x12000000`, для `Server.dll` при
`0x14000000`, для `GoldenLand.exe` при `0x00400000`. Инструмент — `llvm-objdump`
(дизассемблер) и `llvm-strings`/`llvm-readobj`; сырьё — `Get-FileHash`. Секции
`Client.dll`: `.text` RVA `0x1000` (raw==RVA), `.rdata` `0xF5000`, `.data`
`0xF8000` (raw==RVA), `.data1` RVA `0x122000` raw `0x107000`.

### P8-1 — Client импортирует и вызывает DARE (verified)

`llvm-objdump -p Client.dll`: `DLL Name: Dare.dll`, `FirstThunk` RVA `0xF501C`
(VA `0x120F501C`), 31 символ stdcall (`@N`). IAT-слоты идут подряд:
idx0 `MusicHandleEvents@0` `0x120F501C`; idx2 `Set3DPosition@16` `0x120F5024`;
idx3 `Set3DFactors@12` `0x120F5028`; idx5 `StreamCreateFile@20` `0x120F5030`;
idx6 `SampleLoad@24` `0x120F5034`; idx16 `StreamPlay@16` `0x120F505C`;
idx17 `SamplePlayEx@24` `0x120F5060`; idx18 `SamplePlay3DEx@32` `0x120F5064`;
idx22 `ChannelSetAttributes@16` `0x120F5074`; idx24 `ChannelIsActive@4`
`0x120F507C`; idx25 `ChannelSetEAXMix@8` `0x120F5080`; idx26
`ChannelSet3DPosition@16` `0x120F5084`; idx27 `Apply3D@0` `0x120F5088`;
idx28 `ChannelSet3DAttributes@28` `0x120F508C`.

Каждый импорт обёрнут thunk-ом `jmp dword ptr [IAT]` в диапазоне
`0x120D2458`–`0x120D250C` (напр. `0x120D250C: jmp [0x120F501C]`). Скан `E8`-вызовов
подтвердил реальные call-site'ы: `DARE_Init` `0x120C0685` и `0x120C06CA`,
`DARE_CDInit` `0x120C06A7`, `DARE_Start` `0x120C06AC`.
Статус: **verified**.

### P8-2 — `D_PlaySound` (`0x1000007`) и диалоговая озвучка (verified)

ID→handler (в `Server.dll`): `0x14042592 push 0x1403FCEC`; `0x14042597 push
0x1000007`; `0x1404259C mov ecx,[0x14088DDC]`; `0x140425A2 call 0x14004D00`
(регистрация). Т.е. `16777223 = 0x1000007` → `0x1403FCEC`. Handler
`0x1403FCEC` вызывает `0x1404345C(this,[0x14089740])`; тот чистит
`this+0x1BC..+0x2BC` и срезает расширение: `0x140435AF cmp eax,0x3` (длина>3),
`0x140435B4 mov dl,[eax+edi-4]`, `0x140435B8 cmp dl,0x2e`, `0x140435BD mov
byte ptr [eax+edi-4],0`; затем копирует строку в `this+0x1BC`.

Client-путь: `0x120A12B5 push 0x1212E788` (литерал `sounds\dialogs\%s.wav`,
`llvm-strings` file `0x113788`), `0x120A12BB call 0x120E692A` (sprintf),
`0x120A12D0 call 0x120BFBA4` (загрузка в свободный слот), `0x120A132D call
0x120BF928` (пуск), `0x120A1353 call 0x120BF730` (атрибуты канала). Хэндл
хранится в `[esi+0x2A0]`.
Статус: **verified** (бинд ID — общий серверный; Client строит путь и играет).

### P8-3 — резолвер аудио-пути (verified)

`0x120BEF2C`. Срез последнего расширения (длина≥4 и `buf[len-4]=='.'`):
`0x120BEF7C cmp eax,0x4`; `0x120BEF81 mov dl,[esp+eax-4]`; `0x120BEF85 cmp
dl,0x2e`; `0x120BEF8A mov byte ptr [esp+eax-4],0`. Таблица расширений
`[0x120F9040]`: idx0 `0x121320A0` = `.wav`; idx1 `0x121320A8` = `.ogg`;
idx2 `0x12122710` — пустая строка-сентинел (первый байт `0x00`; текст
`gv_double_click_speed` начинается только с `+4`); idx3 `0x120F904C` = `NULL`.
Первая попытка — `.wav` (`0x120BEFB9`), затем цикл `0x120BEFE9 mov
edi,[4*ebx+0x120F9044]` перебирает `.ogg` и завершается на пустой строке.
Проверка существования — виртуальный `call [eax+4]` на `[0x12110F38]`
(`0x120BEFDF`). Вызывается из загрузчика `0x120BFC56`.
Порядок **`.wav`→`.ogg`** подтверждён (совпадает с p8b, расходится с
provisional `.ogg`→`.wav`).
Статус: **verified**.

### P8-4 — `gv_sound_*`: слоты и дефолты (verified)

Регистратор `0x120029A7`–`0x12002A0E` вызывает виртуальный `[vtbl+0x10]`
`(name, default, 0)` и пишет хэндл в глобал:

| ключ | VA строки | default (push) | глобал-хэндл |
|---|---|---|---|
| `gv_sound_effect_vol` | `0x12122AAC` | `0x64` = 100 (`0x120029AD`) | `0x12106B08` |
| `gv_sound_speak_vol` | `0x12122AC0` | `0x64` = 100 (`0x120029C2`) | `0x12106B04` |
| `gv_sound_music_vol` | `0x12122AD4` | `0x23` = 35 (`0x120029D7`) | `0x12106B00` |
| `gv_sound_eax` | `0x12122AE8` | `0x1` (`0x120029EC`) | `0x12106AFC` |
| `gv_sound_fading` | `0x12122AF8` | `0x12C` = 300 (`0x12002A01`) | `0x12106AF8` |

Статус: **verified** (Client). Дубль регистрации в `Server.dll` в этой задаче
повторно не дизассемблировался.

### P8-5 — `BLK_SENV` принадлежит `GoldenLand.exe` (verified)

`GoldenLand.exe` SHA-256 `7854019E...09FF` (совпал), ImageBase `0x00400000`.
`llvm-strings`: `BLK_SENV` только в exe, file-offset `0x51CA8`; в `Client.dll`
и `Server.dll` строк `SENV`/`dayloop`/`nightloop`/`ambience` нет. Секция
`.data1` RVA `0x7F000`, raw `0x4C000` ⇒ `0x51CA8` → RVA `0x84CA8` → **VA
`0x484CA8`** (в p8b это значение записано как «VA `0x84CA8`» — фактически это
RVA; корректировка). Единственный xref — `0x4272AA push 0x484CA8` в
LVL-диспетчере блоков (соседи: `BLK_CGRP` `0x4271EB`, `BLK_DOOR` `0x4272CF`).
Ветка SENV: `0x4272BE mov ecx,[0x46D864]`; `0x4272CD call dword ptr [edx]`
(virtual-call `vtable[0](&cursor)`). `[0x46D864]` = RVA `0x6D864` лежит в
`.data` BSS (`VirtualSize 0x39E58 > RawDataSize 0x7000`), т.е. приёмник
выставляется в рантайме (статически тело не разрешается; live — ниже/D-133).
Статус: **verified** (live Task 6, §P8-LIVE): 4 записи `l1_1` совпадают с
SENV 1:1 по `x,y,z,radius,vol_a,vol_b,field6/7,b,c,d`; исключение — `mech a`
(live `0`≠SENV `25`, P8-B14). Тело парсера `[0x46D864]` разрешено
2026-12-11 (D-133): live `[0x46D864]=0x03E18BE8`, vtable `0x12131E70`,
slot0 `Client.dll 0x120BDBC0`; 48 B (`path`+8 float+4 u32) → записи
stride `0x3C`, маппинг совпал с портом.

### P8-6 — listener / camera mode / orientation (verified)

Объект — `DAT_12110F14` (`0x120C1486`/`0x120C14AD` загружают
`[0x12110F14]`). Апдейт `0x120BCD1C`; его вызывает `0x120BDB9B` после записи
клеток `+0x38/+0x3C` (`0x120BDB93/0x120BDB96`), затем `0x120BDBA9` зовёт
scheduler `0x120BC5A4`. Камера-режим `[esi+0x34]`:
`<0`→skip (`0x120BCD28`); `0/1`→дефолты (`0x120BCD33`–`0x120BCD76`);
`2`→`+0x4C=[+0x40]` (`0x120BCD9B`–`0x120BCDE5`). Дефолты:
`+0x4C=0x3FC00000` (1.5f), `+0x50=0`, `+0x54=0xBF800000` (−1.0f),
`+0x58=0`, `+0x5C=0`, `+0x60=0`, `+0x64=0x3F800000` (1.0f). Позиция:
`0x120BCE0B fild [esi+0x38]`, `0x120BCE0E fild [esi+0x3C]`, `0x120BCE13
fstp [esi+0x44]`, `0x120BCE16 fstp [esi+0x48]`. Вызовы: `0x120BCD8E call
0x120C13B0` = `DARE_Set3DFactors@12` с (−1,1,1) (`push 0xBF800000`, `0x3F800000`,
`0x3F800000`); `0x120BCE2F call 0x120C13C4` = `DARE_Set3DPosition@16(&+0x44,
0, &+0x50, &+0x5C)` и сразу `DARE_Apply3D@0` (`0x120C13DC`). Per-source
3D-позиция/атрибуты — `0x120BFAFE` (`ChannelSet3DPosition`), `0x120BD4EE`
(`ChannelSet3DAttributes`, min/max, 360,360,100).
Статус: **verified** (static + live §P8-LIVE). Live `l1_1`: `camera_mode=2`,
`listener_pos=(69,69,30)`, `front=(0,0,-1)`, `top=(0,-1,0)` — ровно ветка
`mode==2` (`+0x4C=[+0x40]=30.0f`, A `(0,0,-1)`, B `(0,-1,0)`). Порт передаёт
mode 2 (`z=30`, front `(0,0,-1)`, top `(0,-1,0)`, generic `Mixer::Listener`
`top×front` basis) — соответствует; mode 0/1 overloads остаются для тестов
(P8-B12 закрыт, D-125).

### P8-7 — музыка/день-ночь: ресурсы и policy (verified)

Тип ресурса: `0x120BFBA4` выбирает слот `0x10000000+` через `IsActive`
(`0x120BF800`), `0x120BFC00` резолвит путь (`0x120BEF2C`) и передаёт тип в
`0x120C0E78`: тип 0 → `_DARE_SampleLoad@24` (`0x120C103D` → thunk
`0x120D24E8` → `[0x120F5034]`); тип 1 → `_DARE_StreamCreateFile@20`
(`0x120C116B` → `0x120D24EE` → `[0x120F5030]`); тип 2 → тот же
`StreamCreateFile` (`0x120C1208`). `_DARE_StreamPlay@16` (`[0x120F505C]`):
`0x120BFAC2 push edx` (vol), `0x120BFAC3 push ebx` (flags), `0x120BFACA push 1`,
`0x120BFACC push handle`, `0x120BFAD0 call 0x120D24A6`; `flags=4` когда
`param_9!=0` (`0x120BFAB3`–`0x120BFABC`). Music-wrapper `0x120BF240` пушит
`param_9=1` (`0x120BF249`) ⇒ flags=4, затем fade `0x120BF43C`. Строки музыки
присутствуют (`music\about.ogg` file `0x110FF8`, `music\titles.ogg` `0x111008`,
`music\snowin_winter.ogg` `0x1115E4`). `_DARE_MusicHandleEvents@0`
(`[0x120F501C]`) импортирован, но единственная ссылка — сам thunk
`0x120D250E`; прямого `E8`-вызова в `.text` нет.
Семантика «flags=4 = loop» выведена из консистентности (не из имени API).
День/ночь (P8-B3, research `p8b3-daynight-policy.md`, D-131): слот музыки
`+0x1c` — DARE stream (loader type 1/2; `0x120bfe36..` picks 2 when param
zero else 1), слоты `+0x24`/`+0x2c` — DARE
**samples** (loader type 0). `FUN_120bc5a4`/`FUN_120bcd1c` берут
непрерывный factor `FUN_120afcac` (`DAT_12110ef8` vtable `+0xc`): `f=0` до
07/после 22, `f=1` в 08–20, линейные рампы в 07/21; day volume
`gv_sound_effect_vol*f`, night `*(1-f)` каждый тик; стоп только при точных
`f==0`/`f==1` (нет порога `0.5`); start/stop fade `1000` ms. Client
выбирает и кроссфейдит, host владеет только часами. Residual unverified:
точный day/night path resource и host→Client clock sync.
Статус: **verified**; порт эквивалентен после **P8-B17** (D-132): два loop
sample-клипа, continuous `f`/`1-f`, 1000 ms, без порога `0.5`; music остаётся
stream. `MusicHandleEvents` → P8-B4.

### P8-8 — scheduler: интервалы, флаги, таймеры, группа (verified)

Апдейт `0x120BC5A4` на объекте `DAT_12110F14`. Запись stride `0x3C`
(`[esi+0x04]` массив, `[esi+0x08]` count). Таймеры: `0x120BC5B0 mov
eax,[esi+0x74]`; `0x120BC5B3 mov [esi+0x78],eax`; `0x120BC5BD call
[0x120F52E0]` (`timeGetTime`); `0x120BC5D3 mov [esi+0x74],eax`; elapsed —
double в `[esp+0x38]`. Поля записи: next-event `+0x04` (сравнение с `+0x78`
`0x120BCA64`), group `+0x38` (`0x120BC9FD`/`0x120BCA42`/`0x120BCB03`),
interval `a=+0x2C`, `b=+0x30` (play `0x120BD08D`/`0x120BD1A2`), `vol_b=+0x20`,
`vol_a=+0x1C`. Флаги записи SENV `+0x34` (не DARE sample flags; P8-B9/D-127):
`0x1` night-only / `0x2` day-only (`0x120BC81F`–`0x120BC845`,
`0x120BCEEA`/`0x120BCF00`, `0x120BD0CC`/`0x120BD118`; при `0x80` задают
направление fade `1−elapsed`/`elapsed`);
`0x4` random position (`0x120BD392`–`0x120BD3F6`, `rand*[+0x18]`, `fsincos`);
`0x8` random interval (`0x120BD19A`–`0x120BD226`, `a<b` → `a*100+rand*(b−a)*100`);
`0x40` 2D-ветка vs 3D (`0x120BD331`, `0x120BCE8A`);
`0x80` loop (`0x120BC814`, `0x120BCEC6`, `0x120BD336`, `0x120BD42B`; loop-аргумент
`SamplePlay*`, не «3D-затухание»);
`0x100` VAM/mono (`0x120BD3F9`–`0x120BD411`, `SampleSetVAMParams(handle,2,0)`, не EAX).
DARE `SampleInfo+0xC & 0x8` (`0x120BF98B`) — другое пространство (3D-сэмпл).
Статус: **verified** (static per-bit + live §P8-LIVE, P8-B9/D-127; код порта
уже совпадал: `0x80` loop, `0x8` random, `0x1/0x2` day/night). Группа `+0x38`
не моделируется (P8-B10). Live `l1_1`: `+0x74/+0x78 =
35286116/35286116`; `a/b/c/d` = `0/40/0x80/0`,`14/43/0x8/0`,`14/31/0x8/0`,
`12/31/0x8/0`. `+0x04` (next-event) rec0/rec1 уже в прошлом, rec2/rec3 — на
~1.3–1.7 s в будущем, что согласуется с планировщиком. `mech a` live `0`≠SENV
`25` и ≠ prior live oracle 2026-12-09 `25` (`p8c:446`) — P8-B14: Client
`0x120BE03A` store затем `0x120BE05D` zero для `c&0x80` (load-time, не runtime
mutation); порт использовал raw `a` как `interval_min_ms` → P8-B16
(закрыто 2026-12-11, D-129). `+0x08` —
heap-указатель пути (не таймер, P8-B15).

### P8-9 — `vol_a`/EAX, `cfg`, effect-volume (verified)

`cfg`: `0x120BC626 mov eax,[0x12106B08]`; `0x120BC62B mov edx,[eax+0x8C]`
(повтор `0x120BC7DC`, `0x120BD2AA`, `0x120BCFAB`). Влияние effect-volume:
`0x120BCFAB mov eax,[0x12106B08]`; `0x120BCFB0 fild dword [eax+0x8C]`;
`0x120BCFB6 fmul dword [edx+ebx+0x20]`
(= effect × `vol_b`) → округление → `ChannelSetAttributes` `0x120BCFE3`
(thunk `0x120BF884` → `[0x120F5074]`). 3D-ветка: `0x120BD2AA mov
ebp,[eax+0x8C]`; `0x120BD2BD fld [edx+esi+0x20]` (vol_b) сравнение/масштаб.
`vol_a (+0x1C)` → EAX-mix: `0x120BD4A3 push [ebp+0x1C]`; `0x120BD4A6 push
[ebp]`; `0x120BD4AF call 0x120BF7C4`, а `0x120BF7C4` зовёт thunk
`0x120D2470` = `jmp [0x120F5080]` (`_DARE_ChannelSetEAXMix@8`). Тот же
effect-volume применяется и в обновлении записей (`0x120BC84F`–`0x120BC88F`).
Статус: **verified** (static + live §P8-LIVE). Live `effect_volume=100`
(`cfg=[0x12106B08]+0x8C`), что согласуется со значением-дефолтом
`gv_sound_effect_vol` (100, P8-9); идентификация слота `cfg`↔`gv_sound_effect_vol`
остаётся статической (снимок подтверждает значение, не слот). «EAX» — по
имени импорта.

### P8-LIVE — live-снимок аудио-менеджера `l1_1` (Task 6)

Источник: read-only `--audio-scan` по запущенному оригиналу (PID 20272),
уровень `l1_1`. Файл: `C:\Users\volog\AppData\Local\Temp\audio-l1_1.txt`
(UTF-8; `LastWriteTime` 2026-12-10 20:54:07 локального времени машины).
Провенанс в файле: `# source=gl_live_capture read-only`,
`# client_base=0x12000000`, `# client_module=I:\Games\Златогорье-2\Client.dll`
⇒ база Client совпадает с §0. Значения прочитаны через `ReadProcessMemory`
(без записи в процесс/DRM). Инструмент — `tools/live/gl_live_capture.cpp`
(`read_audio_manager`, `write_audio_capture`); поля и смещения — как в коде.

Снимок менеджера (значения дословно из файла):

| поле | значение | смещение |
|---|---|---|
| `format` | `gl-audio-live-1` | — |
| `manager` | `0x42a4b70` | `[0x12110F14]` (RVA `0x110F14`) |
| `count` | `4` | `manager+0x08` |
| `camera_mode` | `2` | `manager+0x34` |
| `listener_cells` | `69,69` | `manager+0x38/+0x3C` |
| `listener_pos` | `69,69,30` | `manager+0x44/+0x48/+0x4C` |
| `listener_front` | `0,0,-1` | `manager+0x50/+0x54/+0x58` |
| `listener_top` | `0,-1,0` | `manager+0x5C/+0x60/+0x64` |
| `timer_now` | `35286116` | `manager+0x74` (`timeGetTime`) |
| `timer_prev` | `35286116` | `manager+0x78` |
| `effect_volume` | `100` | `[0x12106B08]+0x8C` (`cfg`) |

Записи (`sound=`; порядок полей файла:
`id | +0x04 | +0x08 | x | y | z | +0x18 | +0x1C | +0x20 | +0x24 | +0x28 | a | b | c | d`):

| # | id | `+0x04` next-ms | `+0x08` heap-path | x,y,z | `+0x18` | `+0x1C` vol_a | `+0x20` vol_b | `+0x24` f6 | `+0x28` f7 | a | b | c | d |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 0 | 4294901763 (`0xFFFF0003`) | 29560844 | 71182112 | 7,13,0 | 5 | 1 | 1 | 4.1 | 63.8 | 0 | 40 | 128 (0x80) | 0 |
| 1 | 4294901764 (`0xFFFF0004`) | 35282882 | 71184920 | 26,53,0 | 5 | 1 | 0.7 | 3.9 | 60.5 | 14 | 43 | 8 | 0 |
| 2 | 4294901765 (`0xFFFF0005`) | 35287796 | 71185496 | 29,69,0 | 5 | 1 | 0.76 | 3.7 | 52.9 | 14 | 31 | 8 | 0 |
| 3 | 4294901766 (`0xFFFF0006`) | 35287408 | 71185352 | 86,49,0 | 5 | 1 | 0.7 | 3.4 | 50.4 | 12 | 31 | 8 | 0 |

Интерпретация (сопоставление с §2.5–§2.9 и `p8c-positional-audio.md`):

- **`+0x08` — heap-указатель на буфер пути, НЕ таймер.** Четыре значения лежат
  в одном heap-регионе: `71182112=0x043E2720`, `71184920=0x043E3218`,
  `71185496=0x043E3458`, `71185352=0x043E33C8`, что согласуется с `char*`
  буфером пути (`p8c` §2: `+0x08` = heap-буфер пути; free в деструкторе
  `FUN_120be598:124037-124040`). Имя `timer_other` — унаследованный **misnomer
  в обоих местах**: поле инструмента и колонка `+0x08` («timer/other») в
  `p8c` live-oracle таблице; таймер здесь только `+0x04` (P8-B15).
- **`+0x04` = next-event (ms):** rec0 `29560844` и rec1 `35282882` уже в
  прошлом (`< timer_now`), rec2 `35287796` и rec3 `35287408` — в будущем на
  ~1.3–1.7 s; согласуется с `0x120BC5A4`/`0x120BD02C`.
- **`a,b,c,d` (live) vs `BLK_SENV` (`p8c` §3):** rec1–3 (`bulk`) совпадают 1:1
  (`14/43/0x8/0`, `14/31/0x8/0`, `12/31/0x8/0`); rec0 (`mech`, `0xFFFF0003`)
  `b=40,c=0x80,d=0` тоже совпадают, но **`a`: live `0` ≠ SENV `25` и ≠ prior
  live oracle 2026-12-09 `25`** (`p8c-positional-audio.md:446`) — реальное
  расхождение (P8-B14). Статика (Task 1) объясняет его без runtime-мутации:
  Client SENV-ридер пишет `a=25` (`0x120BE03A`), затем обнуляет `rec.a` при
  `c&0x80` (`0x120BE05D`) в том же load-time вызове; prior `25` — снимок
  до/вне ридера. Остальные поля (`x,y,z, radius=5,
  vol_a=1, vol_b=1/0.7/0.76/0.7, f6=4.1/3.9/3.7/3.4, f7=63.8/60.5/52.9/50.4`)
  совпадают 1:1 с SENV ⇒ host-маппинг `BLK_SENV→0x3c` подтверждён live (P8-5).
- **`camera_mode=2`, `listener_pos.z=30`, `front=(0,0,-1)`, `top=(0,-1,0)`** —
  точно ветка `mode==2` §2.6/`p8c` §1 (`+0x4C=[+0x40]` дефолт `30.0f`; A
  `(0,0,-1)`, B `(0,-1,0)`). Это **опровергает** ожидание `p8c` §9.2 («изо-камера
  `l1_1` = режим 0/1, z=1.5») и обоснование §1 через `radius²=25`: гейт
  слышимости — `field7` `+0x28` (50.4…63.8), а `radius` `+0x18`(=5) — радиус
  случайного смещения. При z=30 ближайшие источники остаются в пределах
  `field7`: rec2 `d=√(40²+0²+30²)≈50.0 < 52.9`, rec3 `d≈39.9 < 50.4`,
  rec1 `d≈54.8 < 60.5` (слышны), rec0 `d≈88.8 > 63.8` (за гейтом). ⇒ порт с
  фиксированным z=1.5 (mode 0/1) не соответствовал рабочему `l1_1` (P8-B12;
  закрыто D-125 — порт передаёт mode 2 `z=30`, front `(0,0,-1)`, top
  `(0,-1,0)`). **Оговорка:** это конкретное
  состояние камеры/вид `l1_1`; z=30 (и mode 2) нельзя хардкодить для всех
  видов/уровней без отдельного оракула.
- **`effect_volume=100`** — live `cfg` действительно 100; согласуется со
  значением-дефолтом `gv_sound_effect_vol` (P8-9). Это подтверждает
  **значение-дефолт**, но не идентичность слота (`cfg`↔`gv_sound_effect_vol`
  остаётся статической привязкой).
- `timer_now==timer_prev==35286116` — снимок попал в момент, когда `+0x78` уже
  равен `+0x74`; на семантику полей не влияет.
- `listener_cells=(69,69)` здесь vs `(91,78)` в prior live-oracle 2026-12-09
  (`p8c:425`) — разные позиции камеры/моменты снимка, не противоречие.

Расхождения для Task 7 (записать оба факта, порт не «чинить» здесь):

- `p8c-positional-audio.md` §1/§9.2 ожидает mode 0/1 (z=1.5) и обосновывает это
  `radius²=25`; live — mode 2 (z=30), гейт по `field7` (+0x28). Оба варианта
  зафиксированы; актуальный live-факт — mode 2.
- `p8c` §3 таблица `mech a=25` **и** prior live oracle 2026-12-09 `a=25`
  (`p8c-positional-audio.md:446`); текущий захват `a=0`
  (`audio-l1_1.txt:15`). Оба значения зафиксированы; объяснено Client
  load-time zeroing `0x120BE05D` для `c&0x80` (P8-B14; порт-фикс P8-B16
  закрыт 2026-12-11, D-129).

### P8-10…P8-12 details (Task 3, static re-verification)

Все VA `dare.dll` при `ImageBase=0x10000000` (`RVA=VA−0x10000000`); `.text` RVA
`0x1000` (raw==RVA). `dsound.dll` — `C:\Windows\SysWOW64\dsound.dll`,
`ImageBase=0x51080000`. Инструменты: `llvm-objdump` (дизасм), Ghidra 12.1.4
headless (`DecompileAt.java`), чтение байтов файла (`BitConverter`). SHA обоих
файлов совпали с §0.

### P8-10 — DARE 3D API: аргументы и маппинг (verified)

`DARE_ChannelSet3DAttributes@28` (`0x10008D70`, RVA `0x8d70`). Формат-строка
лога `0x10026C74`: `DARE_ChannelSet3DAttributes( handle = 0x%08x, mode = %d,
min = %g, max = %g, iangle = %d, oangle = %d, outvol %d )`. Запись полей
(`0x10008E0B`–`0x10008E7F`):

| arg | смысл | поле канала | vtable-слот |
|---|---|---|---|
| a1 | mode | `+0x4d0` | `+0x48` |
| a2 | min distance | `+0x4d4` | `+0x44` |
| a3 | max distance | `+0x4d8` | `+0x40` |
| a4 | iangle | `+0x4dc` | `+0x34` (в паре с a5) |
| a5 | oangle | `+0x4e0` | `+0x34` |
| a6 | outvol (%) | `+0x4e4` | `+0x3c` |

`outvol` валиден `1..100` (`0x10008E99`); вне диапазона — не применяется.
Конверсия в сотые доли дБ: default `2000·log10(p·0.01)` — инструкции
`0x10008ECB fild [esp+0x34]` (p), `0x10008ECF fmul qword [0x100241C8]`=0.01,
`0x10008ED5 fldlg2`, `0x10008ED7 fxch st(1)`, `0x10008ED9 fyl2x`,
`0x10008EDB fmul qword [0x10024170]`=2000.0. `fldlg2`+`fyl2x` считают `log10`
(`log10(2)·log2(p·0.01)=log10(p·0.01)`), не `log2`.
Ветка «log curves» при `[0x10161080]!=0`: `5000·log10(p)−10000`
(`0x10008EB5`–`0x10008EC3`, `0x10024188`=5000.0, `0x10024180`=10000.0).
Get-зеркало `DARE_ChannelGet3DAttributes@28` (`0x10008390`) отдаёт
`+0x4d0..+0x4e4` в том же порядке.

`DARE_Set3DFactors@12` (`0x10005D70`). Формат `0x100267D4`:
`DARE_Set3DFactors( distf = %g, rollf = %g, doppf = %g )`. Каждый аргумент
сравнивается с `0.0` (`fcomp dword [0x100241B8]`, константа = `0.0`),
`test ah,1; jne skip` ⇒ negatives (и NaN) **не применяются**. Сеттеры
(listener `[0x10161034]`): a1(distf)→`[ecx+0x2c]` (`0x10005DD1`),
a2(rollf)→`[ecx+0x3c]` (`0x10005DF4`), a3(doppf)→`[ecx+0x2c]` (`0x10005E17`).
При `[0x10161034]` = `IDirectSound3DListener`: `+0x2c`=SetDistanceFactor,
`+0x3c`=SetRolloffFactor, `+0x30`=SetDopplerFactor ⇒ **doppf ошибочно уходит
в SetDistanceFactor**, сеттер доплера не вызывается (quirk DARE). Клиент шлёт
`(-1,1,1)` (`0x120BCD8E`→wrapper `0x120C13B0`): distf=−1 skip;
rollf=1→SetRolloffFactor(1); doppf=1→SetDistanceFactor(1); итог:
DistanceFactor=1, RolloffFactor=1, DopplerFactor=default(1) — поведение не
меняется.

`DARE_Apply3D@0` (`0x10005C20`): `mov eax,[0x10161034]; ... call [ecx+0x44]` =
`CommitDeferredSettings` (listener vt `+0x44`). Формат `0x10026798`
`DARE_Apply3D()`. Т.е. deferred-настройки коммитятся явно.

Client call-sites (thunks: `0x120D245E`=ChannelSet3DAttributes,
`0x120D246A`=ChannelSet3DPosition, `0x120D2500`=Set3DPosition,
`0x120D24FA`=Set3DFactors, `0x120D2464`=Apply3D, `0x120D249A`=SamplePlay3DEx,
`0x120D24A0`=SamplePlayEx, `0x120D24F4`=SetEAXParameters):
- `0x120BD4D7`–`0x120BD4EE`: `push 0x64(outvol)`, `push 0x168(oangle)`,
  `push 0x168(iangle)`, `push edx(max=record+0x28)`, `push ecx(min=+0x24)`,
  `push 0(mode)`, `push handle` → wrapper `0x120BF730` резолвит handle и
  пробрасывает тот же порядок (`0x120BF75C`–`0x120BF775`).
- `Set3DPosition`/`ChannelSet3DPosition`/`Apply3D`: обёртки `0x120C13C4`,
  `0x120BF780`, `0x120BF730`; listener update — `0x120BCD8E`/`0x120BCE2F`
  (P8-6).

`DARE_SamplePlay3DEx@32` (`RVA 0x5570`, `ImageBase+0x5570`): формат
`0x10026758` `DARE_SamplePlay3DEx( handle, volume, loop )`; аллоцирует канал,
копирует `SampleInfo`. У клиента generic-play wrapper `0x120BF928` вызывает
его при `sampleFlags & 0x8` (`0x120BF98B test dl,8`; `0x120BF9BF`/`A42`),
иначе `SamplePlayEx@24` (`0x120BF9E8`/`A6B`). Позиция источника ставится
затем `ChannelSet3DPosition` (`0x120BFAFE`) и `Apply3D` (`0x120BFB1E`).
`DARE_StreamPlay@16` (`RVA 0x7340`): формат `0x10026A1C`
`DARE_StreamPlay( handle, flush, flags )`; `handle==0x6FFFFFFF` → music-path
(`MusicPlay`), `flags & 0x4` → `MusicSetLoop(1)` (`0x10007380`/`0x100073AB`)
⇒ бит `0x4` = loop подтверждён кодом DARE (P8-7). Клиент: `0x120BFACA`–D0
`push handle,1,flags,vol`.

### P8-11 — DS3D distance/pan: свежая сверка (формулы verified, геометрия verified)

Повторный прогон Ghidra (`%TEMP%\ghidra_dsound`, `DecompileAt.java` →
`%TEMP%\dsound_rev\reverify3.c`) и `llvm-objdump` на `dsound.dll` SHA
`6B6220AF…9671B5`, `ImageBase=0x51080000`. Результаты совпали с
`p8d-ds3d-distance-pan.md`:

- **Distance** `FUN_510a5ec0` (RVA `0x25ec0`), decompiled:
  `gain = fVar2/((fVar1-fVar2)*local_10+fVar2)`; `d≤min || rolloff≤0 → 1`;
  `d>max → d=max, флаг +0xd4=1`; rolloff = `[listener+0x5c]`.
- **Mute-gate** `FUN_510a635e` (RVA `0x2635e`): флаг `+0xd4` (или
  `gain·cone ≤ 0`) → `−10000`; иначе `ftol(602.059991328·log2(gain·cone))−500`.
  Константа `0x51091050` прочитана из файла = `602.059991328` (double) ⇒
  `d>max` **мьютит**, не клампит.
- **Расстояние** `FUN_510a176f` = `sqrt(x²+y²+z²)`; `FUN_510a6930` SetPosition
  копирует 3 float в `+0xfc/+0x100/+0x104`, кладёт `|vec|` в `+0xbc`.
- **Pan** `FUN_510a610e` (RVA `0x2610e`): читает `+0xfc`(x) и `+0x104`(z),
  `atan2` (`0x5109a2d0`), abs; центр `|x|,|z|<1e-5 → 1/n`; near
  `r=sqrt(x²+z²)<2.5 → w=r/5+0.5`, **два прохода** (`w`, затем `1−w` с
  `angle+π`) → tan-law `FUN_510a656d`.
- **Tan-law** `FUN_510a656d` (RVA `0x2656d`): wrap `Δ=az−angle` в `(−π,π]`,
  выбор neg/pos спикера; `t=tan((A/(A+B))·π/2)`, `g_neg=w/(1+t)`,
  `g_pos=w·t/(1+t)` (сумма = `w`, constant-amplitude).
- **Константы** (побайтово из файла, offset = RVA−0x1000+0x400):
  `0x51091000`=π/2, `0x51090ff8`=1.0, `0x51091018`=π, `0x51091030`=2π,
  `0x51091088`=−π, `0x51091020`=4.0, `0x51091090`=−4.0, `0x51090fb8`=1e-5,
  `0x51091038`(float)=2.5, `0x51091010`(double)=2.5, `0x51091028`=5.0,
  `0x51090fe8`=0.5, `0x51091048`=301.02999, `0x51091050`=602.05999,
  `0x51091078`(float)=1e9, `0x51090f5c`(float)=1.0.
- **Геометрия спикеров (confirmed 2026-12-11, P8-B5/D-130):** `owner+0xb0`
  (массив углов `double[]`) и `owner+0xac` (число спикеров) — поля
  DSound-объекта по `p8d-ds3d-distance-pan.md`; напрямую не читались.
  Статически подтверждено, что `FUN_510a656d` берёт `[[this+0xec]+0xb0]` как
  указатель и `count` из аргумента. Клиент `SetSpeakerConfig` не
  импортирует/не вызывает (§P8-12), поэтому действует DirectSound-default;
  read-only 32-bit probe (`DARE_GetSpeakerConfig`) дал DARE-enum 8 =
  `STEREO|DSSPEAKER_GEOMETRY_WIDE` (3 прогона, exit 0), что по Wine/DS3D
  отображается в `[-90°,+90°]` независимо от geometry. Порт фиксирует
  `[-90°,+90°]` (`mixer.cpp:53`) ⇒ **verified** (speaker-geometry caveat снят);
  live-чтение `owner+0xb0` остаётся опциональным.
- **MS vs Wine (Wine-сторона carried over из `p8d-ds3d-distance-pan.md` §6,
  `dlls/dsound/sound3d.c` master, без pin/hash — в этой задаче не
  перепроверялась):** distance совпадает; `d>max` — MS **mute**, Wine clamp
  (если не `MUTE3DATMAXDISTANCE`); pan — MS **tangent**, Wine equal-power
  (`sqrt`); front (`2 spk ±90`) MS `L=R=0.5`, Wine `0.7071`. Порт берёт MS
  tangent law (`mixer.cpp:52 pan_tangent`) — верно.

### P8-12 — EAX / occlusion / doppler / cone (verified; EAX used)

Импорт-таблица `Client.dll`→`Dare.dll` (31 символ) содержит
`DARE_SetEAXParameters@16` (slot4 `0x120F502C`, thunk `0x120D24F4`) и
`DARE_ChannelSetEAXMix@8` (slot25 `0x120F5080`, thunk `0x120D2470`).
**Отсутствуют** в импорте: `DARE_ChannelSetObstruction*`,
`DARE_ChannelSetOcclusion*`, `DARE_Set3DAlgorithm`, `DARE_SetSpeakerConfig`,
doppler/velocity-сеттеры. `llvm-strings` по Client/Server/GoldenLand находит
только `_DARE_ChannelSetEAXMix`, `_DARE_SetEAXParameters`, `gv_sound_eax`,
`eax_factor` (нет `Occlusion/Obstruction/Set3DAlgorithm/SetSpeakerConfig/
Doppler/Velocity`) ⇒ **not used** (статически).

- **EAX — используется.** Call `0x120BD680`–`0x120BD6C6`:
  `[0x12106AFC]`(`gv_sound_eax`)→`[+0x8C]`; если `0` → `env=0,vol=0`
  (`push 0,push 0`), иначе 4 поля `+0xc/+0x10/+0x14/+0x18`. Формат
  `DARE_SetEAXParameters(env,vol,decay,damp)` `0x10026D88`. Второй вызов
  `0x120BE387` (после listener-update `0x120BCD1C`) — 4 поля безусловно.
  `ChannelSetEAXMix` — `0x120BD4AF` (P8-9).
- **Cone — используется, но выключен:** `ChannelSet3DAttributes` c
  iangle=oangle=`360`, outvol=`100` (`0x120BD4E8`–`0x120BD4EE`) ⇒
  всенаправленный конус, 0 дБ снаружи.
- **Doppler/velocity — не используется:** нет импортов; `Set3DFactors`
  doppf=1 уходит в `SetDistanceFactor` (quirk §P8-10), доплер дефолтный;
  velocity источника не задаётся.
- **Порт (`src/audio/src/mixer.cpp`):** distance `att=min/d` при `d≤outer`,
  иначе `0` (mute); pan — tangent, stereo `±90`, near-field two-pass
  (`pan_tangent`, `mixer.cpp:52`); **EAX/cone/occlusion/doppler не
  моделируются**. Cone/occlusion/doppler игре не нужны (cone=360, нет
  occlusion, доплер дефолт); **EAX-реверб — реальный пробел**, если
  `gv_sound_eax=1` (default).

## 3. Findings and backlog

- Порядок расширений — **`.wav` → `.ogg`** (P8-3/P8-7), подтверждён свежим
  дизассемблером; provisional-вариант `.ogg`→`.wav` в спеке неверен.
- `[0x120F9048]` кажется «строкой `gv_double_click_speed`», но по указателю
  `0x12122710` первый байт — `0x00`, т.е. это **пустой сентинел**; текст ключа
  начинается с `0x12122714`. Перебор реально = `.wav`, `.ogg`.
- `GoldenLand.exe`: `BLK_SENV` корректно указан как RVA `0x84CA8`; **VA =
  `0x484CA8`** (в p8b стояло «VA `0x84CA8`»). Парсер за virtual-call на
  BSS-объект — статически не доказан.
- `MusicHandleEvents@0` импортирован, но прямого вызова нет — возможен вызов
  через `vtable`/не-`E8` или мёртвый импорт (не подтверждено). — superseded 2026-12-12: called via WndProc 0x8001 (B4, p8-p3-residuals.md §B4)
- Backlog (P8): **P8-B1** (`P1`, **закрыто Task 6**) live `BLK_SENV→0x3c` —
  подтверждено (§P8-LIVE, кроме `mech a`, P8-B14); **P8-B2** (`P2`, **закрыто
  2026-12-11**, D-133): `[0x46D864]`→`0x03E18BE8`→vtable `0x12131E70`→slot0
  `Client.dll 0x120BDBC0`, `48B→0x3C` совпал с портом; **P8-B3** (`P2`, **closed
  2026-12-11**, D-132: original policy verified static 2026-12-11/D-131, port
  parity via **P8-B17**); **P8-B4**
  (`P3`) уточнить, вызывается ли `DARE_MusicHandleEvents` в оригинале —
  **closed 2026-12-12** (см. `p8-p3-residuals.md` §B4): вызывается (WndProc
  msg `0x8001`; отправитель unverified).
- Backlog (Task 3): **P8-B5** (`P2`, **closed 2026-12-11**, D-130) —
  геометрия спикеров DS3D `[-90,+90]` подтверждена DARE 32-bit probe
  (stereo/wide); P8-11 → `verified`; **P8-B6** (`P3`) доименовать доп. аргументы `SamplePlay3DEx`/`StreamPlay`
  (a3 и extras) — **closed 2026-12-12** (см. `p8-p3-residuals.md` §B6);
  **P8-B7** (`P1`, campaign parity) — EAX-реверб: оригинал зовёт
  `SetEAXParameters` при `gv_sound_eax=1`, порт его **не** моделирует;
  **P8-B8** (`P3`) — порт distance использует `min/d` (rolloff=1) вместо
  общей `min/(min+rolloff(d−min))`; при rolloff≠1 разойдётся — **closed
  2026-12-12** (D-134: rolloff default 1, общая формула реализована).
- DARE `Set3DFactors`: `doppf` ошибочно уходит в `SetDistanceFactor`
  (`+0x2c`), а не в `SetDopplerFactor` (`+0x30`). В игре маскируется
  (значения = дефолтам 1).
- Backlog (Task 4, порт): **P8-B9** закрыт 2026-12-11 (D-127) — `+0x34` это
  SENV-запись (`[manager+4]+i*0x3c`), не DARE sample flags: `0x1` night-only,
  `0x2` day-only, `0x4` random position, `0x8` random interval, `0x40` 2D,
  `0x80` loop, `0x100` VAM/mono; §P8-8 ошибочно читал `0x8`=loop и
  `0x80`=3D-затухание (последнее — `DARE SampleInfo+0xC & 0x8`, другое
  пространство). Live `mech c=0x80`, `bulk c=0x08`, порт совпал; P8-8 →
  `verified`. **P8-B10** (`P3`) — группа `+0x38`
  моделируется (2026-12-12: sweep нашёл группы на 2/175, `l12_1`/`l1_2`;
  group scheduler реализован — уникальные ids, matured-window start,
  eligible random pick, `60000` ms cutoff, FPU truncate) — **B10b closed
  2026-12-12 (D-137)**; отклонение: оригинал также обрабатывает `group==0`
  в общем цикле, порт держит non-group отдельно. См.
  `p8-p3-residuals.md` §B10, `p8b10b-ambient-groups.md`.
  **P8-B11** (`P3`) — `gv_sound_speak_vol` (default 100) не читается и не
  применяется к диалоговой озвучке; порт играет `D_PlaySound` с gain=1 —
  **closed 2026-12-12** (D-135: читается/применяется, Outcome A).
  **P8-B12** (`P1`, **закрыт 2026-12-11**, D-125) — camera mode 2 (`+0x4C`/`[+0x40]`)
  смоделирован: оригинал на `l1_1` = mode 2 (z=30, front `(0,0,-1)`,
  top `(0,-1,0)`); порт передаёт mode 2 через generic `Mixer::Listener`
  (`top×front` basis), mode 0/1 overloads остаются для тестов.
  **P8-B14** (`P2`, **closed 2026-12-11**) — `mech` live `+0x2C`=0 vs
  SENV/prior live `25` (`p8c:446`) разрешено 2026-12-11: Client SENV-ридер
  `0x120BDBC0` пишет `a`, затем обнуляет `rec.a` для `c&0x80`
  (`0x120BE03A`/`0x120BE05D`, load-time, не runtime-мутация). Фикс
  **P8-B16** (D-129): `Ambience::apply` обнуляет loop `interval_min/span`;
  raw `a` в парсере сохранён, bulk без изменений. **P8-B15**
  (`P3`) — `+0x08` подписан `timer_other` (поле инструмента) и «timer/other»
  в `p8c` live-oracle таблице, но это heap-указатель пути; переименовать/
  задокументировать в обоих местах, чтобы не трактовали как время —
  **closed 2026-12-12**: переименовано в `path_ptr`.
  **P8-B17** (`P2`, **closed 2026-12-11**, D-132) — day/night ambience порт:
  непрерывный `f`/`1-f` crossfade с двумя loops (sample), 1000 ms endpoint
  рампы вместо snap `>=0.5`/fade 300/streams/single voice; glgame передаёт
  raw factor и `SoundBank` как `ClipProvider`; закрывает P8-B3. Full `ctest`
  23/23.

## 4. What was not checked

- Live-снимок `l1_1` **сделан** (Task 6, §P8-LIVE): listener/camera/timers/
  record сняты. Тело SENV-парсера `GoldenLand.exe` (`[0x46D864]`) разрешено
  2026-12-11 (D-133): live-цепочка → `Client.dll 0x120BDBC0` (slot0 vtable
  `0x12131E70`); маппинг `48B→0x3C` подтверждён disasm+live (кроме `mech a`,
  P8-B14, объяснён loop-zeroing).
- **Расхождения для Task 7:** `p8c-positional-audio.md` §1/§9.2 ожидал mode
  0/1 (z=1.5) по `radius²=25`; live — mode 2 (z=30), гейт по `field7` (+0x28).
  `p8c` §3 **и** prior live oracle (`p8c:446`) `mech a=25` vs текущий live
  `a=0`. Оба факта записаны, порт тогда не менялся; объяснено load-time
  zeroing `0x120BE05D` (P8-B14), порт-фикс P8-B16 реализован 2026-12-11
  (D-129).
- `Server.dll`-дубль регистрации `gv_sound_*` повторно не дизассемблировался.
- DARE/DS3D (`P8-10…P8-12`) — **проверено в Task 3** (этот документ, §2.10–2.12).
  Геометрия спикеров `[-90,+90]` подтверждена probe (P8-B5/D-130); не
  разрешено статически: доп. аргументы `SamplePlay3DEx`/`StreamPlay` (P8-B6),
  EAX-реверб в порту (P8-B7).
- Порт (`P8-13…P8-15`) — задача 4 (этот документ, §6–§8).
- Порт: `speak_vol`, EAX-reverb, общая rolloff-формула и группы не
  моделируются (§6.2–§6.3); camera mode 2 смоделирован (P8-B12/D-125);
  Android lifecycle отсутствует (§8).

## 5. Reproduce commands

```powershell
$od="I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin\llvm-objdump.exe"
$rb="I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin\llvm-readobj.exe"
$st="I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin\llvm-strings.exe"
$g="I:\Games\Златогорье-2"
Get-FileHash "$g\Client.dll" -Algorithm SHA256
Get-FileHash "$g\GoldenLand.exe" -Algorithm SHA256
& $od -p "$g\Client.dll" | Select-String 'ImageBase|Dare.dll|DARE_'
& $od -p "$g\GoldenLand.exe" | Select-String 'ImageBase'
& $rb --sections "$g\Client.dll"
& $rb --sections "$g\GoldenLand.exe"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x120bef2c --stop-address=0x120bf100 "$g\Client.dll"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x120bc5a4 --stop-address=0x120bccfb "$g\Client.dll"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x120bcd1c --stop-address=0x120bd02b "$g\Client.dll"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x120bd02c --stop-address=0x120bd652 "$g\Client.dll"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x120bf7c4 --stop-address=0x120bfb60 "$g\Client.dll"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x120c13b0 --stop-address=0x120c1420 "$g\Client.dll"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x1403fcc0 --stop-address=0x1403fd40 "$g\Server.dll"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x14042560 --stop-address=0x140425f0 "$g\Server.dll"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x4271eb --stop-address=0x4272f0 "$g\GoldenLand.exe"
& $st -t x "$g\GoldenLand.exe" | Select-String 'SENV|dayloop|nightloop|ambience'
& $st -t x "$g\Client.dll"  | Select-String 'music\\|sounds\\dialogs'

# --- Task 3: DARE (dare.dll, ImageBase 0x10000000) ---
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x10008d70 --stop-address=0x10008f20 "$g\dare.dll"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x10005c20 --stop-address=0x10005e40 "$g\dare.dll"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x10008390 --stop-address=0x100084b0 "$g\dare.dll"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x10005570 --stop-address=0x10005780 "$g\dare.dll"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x10007340 --stop-address=0x10007400 "$g\dare.dll"
& $rb --coff-imports "$g\Client.dll"          # Dare.dll: 31 симв., EAX/occlusion
& $st "$g\Client.dll" | Select-String 'EAX|Occlusion|Obstruction|3DAlgorithm|SpeakerConfig|Doppler|Velocity'
# формат-строки лога (file offset = VA-0x10000000): 0x10026C74, 0x100267D4,
# 0x10026798, 0x10026758, 0x10026a1c, 0x10026d88; константы 0x10024170..d0

# --- Task 3: DS3D (dsound.dll, ImageBase 0x51080000) ---
$ds="C:\Windows\SysWOW64\dsound.dll"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x510a5ec0 --stop-address=0x510a6000 "$ds"  # distance gain
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x510a610e --stop-address=0x510a62a0 "$ds"  # pan/near
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x510a656d --stop-address=0x510a6710 "$ds"  # tan-law
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x510a176f --stop-address=0x510a1810 "$ds"  # sqrt
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x510a635e --stop-address=0x510a6420 "$ds"  # gain->dB
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x510a6930 --stop-address=0x510a6a30 "$ds"  # SetPosition

$env:JAVA_HOME="I:\goldenland2dec\.local\toolchains\jdk-21.0.12.1+1"
$gh="I:\goldenland2dec\.local\toolchains\ghidra_12.1.4_PUBLIC\support\analyzeHeadless.bat"
$proj="$env:TEMP\ghidra_dsound"; $sc="$env:TEMP\dsound_rev"
& $gh $proj dsound -process dsound.dll -noanalysis -scriptPath $sc -postScript DecompileAt.java "$sc\reverify3.c" 510a5ec0 510a610e 510a656d 510a176f 510a635e 510a6930
```

Task 2 (P8-1…P8-9): Ghidra не потребовалась — xref `BLK_SENV` найден побайтовым
поиском ссылки на строку, диспетчер — `llvm-objdump`. Task 3 (P8-10…P8-12)
использовала и `llvm-objdump`, и повторную декомпиляцию Ghidra (`reverify3.c`).
Ошибок Ghidra нет.

Task 6 (live) — инструмент не перезапускался в этой задаче; использован уже
снятый контроллером файл `C:\Users\volog\AppData\Local\Temp\audio-l1_1.txt`
(§P8-LIVE). Команда, которой он получен (для провенанса):

```powershell
.\tools\live\gl_live_capture.exe --audio-scan --pid 20272 `
    --out "$env:TEMP\audio-l1_1.txt" --timeout 120
```

## 6. P8-13 — порт: реализация и тесты (Task 4)

Метод: статический аудит кода `src/audio`, `src/platform` (audio device),
`tools/glgame`, `tests/audio`, `tests/assets` (`grep`/`read`), без запуска
полного `ctest`. Тестами считаются только реально существующие `TEST_CASE`
(имена приведены дословно).

### 6.1 Покрытие по каждому P8-пункту

> Frozen 2026-12-10 snapshot of the §6 tables; see 2026-12-12 closure (`p8-p3-residuals.md`, `STATUS.md`).

| ID | Реализовано в порту | Тест(ы) | Отклонение |
|---|---|---|---|
| P8-1 DARE import/init | Нет DARE: замена — SDL2 `AudioDevice` (`src/platform/src/audio_device.cpp:49-76`) | — (не воспроизводимо 1:1, DARE не часть порта) | Архитектурная замена; не gap |
| P8-2 `D_PlaySound`+диалог | `native_registry.cpp:348-351`,`:380` (`0x1000007`); `main.cpp:986-992`,`1797-1799`; префикс `sounds/dialogs/` + `.wav`→`.ogg` в `sound_bank.cpp:17-25`,`:33-61` | `test_native_registry.cpp` — `native registry dispatches supported services` (`:46`, play_sound `:68-70`), `native registry rejects a supported call with missing arguments` (`:85`); `test_sound_bank.cpp` — `sound bank prefixes dialog paths and resolves the .wav candidate`, `...falls back to .ogg when .wav is missing`; `test_dialogs.cpp:211-227`; real: `test_audio_real.cpp:14` (декод диалог `.ogg`) | Эквивалентно: префикс/резолв через `SoundBank` (громкость диалога — `speak_vol`, см. P8-4/P8-B11) |
| P8-3 резолвер пути | `audio_path.cpp:7-24`, порядок `.wav`→`.ogg` (`:17`) | `test_audio_path.cpp` — `resolve_audio_path probes .wav before .ogg` (`:13`), `...keeps an existing explicit path` (`:29`), `...misses loudly with nullopt` (`:40`) | Порт **тоже срезает любой 4-символьный `.xxx`** (`:10-16`, `base.resize(size-4)`). Реальное отличие: при явном `.ogg` порт сначала пробует сам `.ogg` (`:13`), а оригинал всегда начинает с `.wav`; плюс порт требует `size()>4` (оригинал `len≥4`) — край беззнач. имён. На ассетах не проявляется |
| P8-4 `gv_sound_*` defaults | `main.cpp:1000-1001` — music=35, effect=100; `fading` не читается (ambient fade фиксирован 1000 ms, P8-B17/D-132) | — (косвенно: `test_soundscape` volumes) | `speak_vol`(100) и `eax`(1) не читаются: нет `Config::get_int` для них. EAX — см. P8-12; speak — P8-B11 |
| P8-5 `BLK_SENV` 48B→0x3c | `assets` `parse_lvl`→`LvlEnvironment` (`music`,`day_ambient`,`night_ambient`,`sounds`) | real `test_audio_real.cpp` — `audio real: level environment from BLK_SENV` (`:44-75`): music/day/night, 4 sounds, `mech` vol_b/field6/field7/a/b/c, `bulk` | Совпадает с live-оракулом; парсер `[0x46D864]` разрешён 2026-12-11 (D-133 → `Client.dll 0x120BDBC0`, `48B→0x3C`); порт использует те же `field6/field7/vol_b` |
| P8-6 listener/camera mode | `Mixer::set_listener` (`mixer.cpp:85-107`, `Listener` front/top); `glgame` `camera_listener_mode`=2 + `camera_listener` z=30, front `(0,0,-1)`, top `(0,-1,0)` (`main.cpp:660-686`, `:1101-1105`), `--camera-mode` | `test_mixer.cpp` — `mixer mode 2 listener uses top-down distance and pan` (`:550`), `mixer mode 2 near-field uses x/z radius` (`:586`), `mixer positional gain includes listener z` (`:426`); `test_ambience.cpp` — `ambience accepts an explicit mode 2 listener` (`:459`) | Mode 2 (`z=30`, `(0,0,-1)`/`(0,-1,0)`) смоделирован — P8-B12 закрыт (D-125); mode 0/1 overloads остаются для тестов |
| P8-7 music/day-night resources | `soundscape.cpp:27-155` — music stream (`start_music`), `apply(env,float)` с `ClipProvider`, два loop sample-клипа (`update_ambient`), continuous `ambient_vol*f`/`*(1-f)`, 1000 ms; `audio_stream.cpp` | `test_audio_stream.cpp` — `audio stream loops WAV`, `...resamples WAV at non-equal rate`; `test_soundscape.cpp` — `soundscape crossfades day and night clips continuously`, `...stops the day clip at factor zero and restarts it`, `...plays only the day clip at factor one`, `...ambient volume scales the day and night clips`, `...apply starts the music stream`; real `test_audio_stream_real.cpp` (OGG) | Эквивалентно после **P8-B17** (D-132): два loop sample-клипа, непрерывный `f`/`1-f`, 1000 ms, без порога `0.5`; music — stream; `MusicHandleEvents` не моделируется (мёртвый импорт) — superseded 2026-12-12 → B4: called via WndProc `0x8001` (p8-p3-residuals.md §B4) |
| P8-8 scheduler a,b/flags/timers/group | `ambience.cpp:64-76` (loop `c&0x80` → zero interval, random span `c&0x8`), `:89-93` interval/schedule, `:28-32` day/night gate, `:123-184` update | `test_ambience.cpp` — `ambience uses the random interval span when flag 0x8 is set` (`:133`), `...reschedules a one-shot after the clip ends` (`:149`), `...keeps a loop emitter running without restarting` (`:175`), `...gate delays a night-only emitter until night` (`:294`), `...mutes an active night-only loop in the day` (`:315`), `...starts a loop without interval delay` (`:478`) | **Флаги:** порт = `p8c`/live (`0x1` night,`0x2` day,`0x8` random,`0x80` loop); §P8-8 исправлен (P8-B9/D-127). Группа `+0x38` не моделируется (P8-B10). Loop обнуляет `interval_min/span` при `c&0x80` (совпадает с оригиналом `0x120BE05D`; P8-B14/B16 закрыты, D-129) |
| P8-9 vol_a/EAX/cfg/effect | effect: `ambience.cpp:64` vol_b, `:146-149` `effect_volume_<=0`; positional gain ×`effect_volume_` (`:158`) | `test_ambience.cpp` — `ambience uses vol_b as the effective gain` (`:194`), `...treats zero vol_b as full volume` (`:208`), `...ignores vol_a` (`:222`), `...scales positional gain by effect volume` (`:237`), `...does not open streams when effect volume is zero` (`:252`) | `vol_a`/EAX-mix не моделируется (P8-B7) → **coverage partial**; громкость (`vol_b`×effect) и `cfg==0` (`effect_volume_<=0`) реализованы |
| P8-10 DARE 3D mapping | `mixer.cpp:407-443` positional (min/max, mode not needed), `:52-72` tangent pan, `:429-435` near two-pass | `test_mixer.cpp` — `mixer positional pan uses the Microsoft tangent law diagonally` (`:489`), `...blends to the opposite side in the near field` (`:538`), `...near-field front voice keeps symmetry` (`:526`) | Cone (`iangle=oangle=360`,`outvol=100`) не моделируется — эквивалентно (всенаправленно); mode=0 default |
| P8-11 DS3D distance/pan | `mixer.cpp:410-417` distance; `:437-442` gate `distance<=outer`, mute вне; `:52-72` tangent + near `2.5`/`w=r/5+0.5` | `test_mixer.cpp` — `mixer positional attenuation is inverse distance` (`:410`), `mixer positional gate includes the outer boundary` (`:437`), `...fallback uses min distance 1 when inner is zero` (`:514`) | Distance = `min/d` (rolloff=1), общая `min/(min+rolloff(d−min))` не реализована (P8-B8). Геометрия спикеров `±90` подтверждена probe (P8-B5/D-130); mapping `x_ms=dx,z_ms=−dy` (`mixer.cpp:419-420`) — derivation |
| P8-12 EAX/occlusion/doppler/cone | Не моделируются (`gv_sound_eax` не читается) | — | **EAX-реверб — реальный gap** (default `eax=1`), P8-B7; cone(360)/occlusion/doppler игре не нужны |

### 6.2 Сводка статусов (P8-13)

Итог по строкам §6.1 (таблица — источник): **8 полных/эквивалентных, 3 partial,
1 gap** (всего 12).

- Полностью/эквивалентно (8): **P8-1** (архитектурная замена DARE→SDL2,
  эквивалент по функциям), **P8-2, P8-3, P8-5, P8-8** (loop
  `interval_min/span=0` при `c&0x80`, совпадает с оригиналом — P8-B14/B16
  закрыты, D-129), **P8-10**, **P8-6** (mode 2 `z=30`, front `(0,0,-1)`,
  top `(0,-1,0)` — P8-B12 закрыт, D-125), **P8-7** (два loop sample-клипа,
  continuous `f`/`1-f`, 1000 ms — P8-B17/D-132; music stream).
- Partial/с отклонением (3): **P8-4** (нет `speak_vol`/`eax`),
  **P8-9** (EAX-mix/`vol_a` не моделируется, P8-B7), **P8-11** (`min/d`
  вместо общей rolloff-формулы, P8-B8; геометрия подтверждена, P8-B5/D-130).
- Gap (1): **P8-12** (EAX-реверб не моделируется при default `eax=1`).
- Пункты без прямого unit-теста: `gv_sound_*` defaults (P8-4) — проверены
  только косвенно через `test_soundscape`; `D_PlaySound` проверен на уровне
  native-регистрации, не на реальном диалоговом сценарии (manual gate P8a).

### 6.3 Наблюдения по качеству тестов

- Позиционная модель покрыта как unit (`test_mixer`), так и планировщиком
  (`test_ambience`), включая combined z (source+listener).
- Real-тесты: `gl_audio_real_tests` (OGG stream) и `gl_assets_real_tests`
  (`audio real: decodes wav and ogg`, `audio real: level environment from
  BLK_SENV`) — оба skip без `GL_GAME_DIR` (exit 77).
- Нет теста, подтверждающего audible-паритет (это manual gate, §7).

## 7. P8-14 — ручные слышимые гейты (Task 4)

`STATUS.md` для P8a/P8b/P8c/P8d явно фиксирует **manual audible gate open**;
пользовательского pass нет. Поэтому:

| Gate | Срез | Статус |
|---|---|---|
| P8a | SFX/диалог (`--play-sound`) | `open` |
| P8b | музыка + день/ночь эмбиент | `open` |
| P8c | позиционный/3D эмбиент | `open` |
| P8d | DS3D distance/pan (mech тише, east/west) | `open` |

Агент manual pass не подтверждает. Закрытие — только запись пользователя в
`STATUS.md` с результатом прослушивания.

## 8. P8-15 — готовность аудио к Android (Task 4)

### 8.1 Что есть

- **SDL2-бэкенд:** `AudioDevice::open` — `SDL_InitSubSystem(SDL_INIT_AUDIO)`,
  `SDL_OpenAudioDevice(nullptr,0,…)`, `SDL_PauseAudioDevice(id,0)`
  (`src/platform/src/audio_device.cpp:49-76`). Колбэк `audio_callback`
  (`:11-16`) → `Mixer::mix`.
- **Формат:** `AUDIO_S16SYS`, 2 канала, 44100, 1024 сэмпла; измение только
  частоты (`SDL_AUDIO_ALLOW_FREQUENCY_CHANGE`, `:63`); `mixer.set_output(have.freq, have.channels)` (`:70`).
- **Один init на boot:** `main.cpp:946-977`; при ошибке open аудио
  отключается навсегда (`main.cpp:955-960`).
- **Кадровые хуки:** день/ночь + ambience каждый кадр (`main.cpp:1055-1065`),
  stop на выходе (`:1105-1106`).

### 8.2 Пробелы (→ P9 backlog)

- **Нет lifecycle suspend/resume.** Во всём репозитории нет
  `SDL_APP_WILLENTERBACKGROUND`/`DIDENTERFOREGROUND`, `SDL_PauseAudioDevice`
  на фоне, `close()`/reopen на возврате, JNI/NativeActivity-хуков. На Android
  фоновое аудио не приостанавливается и звук не переоткрывается после
  сворачивания/смены устройства.
- **Нет reopen/retry.** Open один раз; потеря/смена устройства или
  `SDL_OpenAudioDevice==0` → аудио мертво до перезапуска.
- **Нет audio focus / ducking** (пауза при звонке, снижение громкости).
- **Нет hotplug** (`SDL_AUDIODEVICEADDED/REMOVED`), переоткрытия по
  `SDL_AudioDeviceEvent`.
- **Фиксированный формат без fallback** (float/low-latency, mono) — на
  Android обычно не проблема через SDL, но нет явной политики.
- **Camera mode 2** (P8-B12) закрыт (D-125), **EAX** (P8-B7) — no-op на этой
  системе (D-126); ни то, ни другое не связано с Android.

Статус P8-15: **partial** — SDL2-путь готов к сборке под Android, но
жизненный цикл (pause/resume/reopen/focus) отсутствует и вынесен в P9.
