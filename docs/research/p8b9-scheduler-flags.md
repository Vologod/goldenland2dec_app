# P8-B9 — Semantics of scheduler flags: SENV `+0x34` vs DARE sample flags

Дата: 2026-12-11. Задача: Task 1 плана P8-B9 (`2026-12-11-p8b9-scheduler-flags`).
Цель: снять противоречие P8-8 (`0x8`=loop, `0x80`=3D-затухание) против
`p8c-followup`/live (`0x8`=random interval, `0x80`=loop) на уровне инструкций и
явно разделить флаги записи SENV (`+0x34`, менеджер `DAT_12110F14`) и флаги
DARE-сэмпла (SampleInfo, `client+0x4014[i]`).

## 0. Файл / база

| Файл | SHA-256 | ImageBase |
|---|---|---|
| `Client.dll` | `FBF213B4B820E767A529556D0F7E4D29EE2202E7E39C3E49043F49D55DAB5C16` | `0x12000000` |

Новый SHA-256 пересчитан в этой задаче (`Get-FileHash`) — совпал с
`parity-audit-p8-2026-12-10.md` §0. Все VA ниже — `Client.dll`
(`RVA = VA − 0x12000000`). Инструменты: `llvm-objdump -d --x86-asm-syntax=intel
--no-show-raw-insn`, декомпилят `.local/decomp/client/decompiled.c`,
чтение констант из файла (`.data1` RVA `0x122000`, raw `0x107000`).

## 1. Структура и базы

- Менеджер аудио — `DAT_12110F14`; записи — массив `[manager+0x04]`, шаг
  `0x3c`, количество `[manager+0x08]`. Поле флагов записи — `rec+0x34`.
- **Все** проверки `+0x34` ниже читают `[manager+0x04] + i*0x3c + 0x34`
  (SENV-запись), а не SampleInfo DARE. Базовый регистр в каждой строке
  вычисляется как `lea ebx,[...] * 0x3c` и складывается с `[manager+0x04]`.
- DARE-сэмпл лежит в клиентском слоте — элементе массива по указателю
  `[esi+0x4014]` (stride `0x10`; `esi` = client): `+0x8` — DARE sample
  `handle`, `+0xC` — channel `handle`. Это **не** SampleInfo: метаданные
  сэмпла отдаёт `DARE_SampleGetInfo@8` (thunk `0x120D2494` → IAT `0x120F5068`)
  в отдельную локальную SampleInfo-структуру, и флаги DARE-сэмпла читаются как
  `SampleInfo+0xC` (см. §3), а не `client+0x4014[i]+0xC`.

## 2. Проверки SENV-записи `+0x34` (по функциям)

`this = manager`; `rec = [manager+4] + i*0x3c`.

### 2.1 `FUN_120BC5A4` (VA `0x120BC5A4`) — планировщик/апдейт

| VA | инструкция | база | бит | смысл |
|---|---|---|---|---|
| `0x120BC810` | `mov eax,[ebx+ecx+0x34]` | `ecx=[manager+4]`, `ebx=i*0x3c` | — | загрузка флагов |
| `0x120BC814` | `test eax,0x80` | та же | `0x80` | гейт fade-ветки (см. ниже) |
| `0x120BC81F` | `test al,0x3` | та же | `0x1|0x2` | нужен day/night-бит |
| `0x120BC833` | `test al,0x1` | та же | `0x1` | `fade = 1.0 − elapsed` |
| `0x120BC83F` | `test al,0x2` | та же | `0x2` | `fade = elapsed` |
| `0x120BCB03` | `mov edi,[ebx+ecx+0x34]` | `ecx=[manager+4]` | — | групповой старт |
| `0x120BCB07` | `test edi,0x1` | та же | `0x1` | day/night-гейт |
| `0x120BCB1A` | `test edi,0x2` | та же | `0x2` | day/night-гейт |
| `0x120BCB88` | `mov edi,[ebx+eax+0x34]` | `eax=[manager+4]` | — | старт записи |
| `0x120BCB8C` | `test edi,0x1` | та же | `0x1` | day/night-гейт |
| `0x120BCBA3` | `test edi,0x2` | та же | `0x2` | day/night-гейт |

Fade-ветка (`0x120BC81F–0x120BC845`) исполняется только если
`(flags&0x80)!=0 && (flags&3)!=0`; то есть `0x80` — предусловие непрерывного
fade для **loop + day/night** записей, а `0x1/0x2` задают направление
(`1−elapsed` / `elapsed`). Декомпилят: `decompiled.c:123052-123075`,
`123186-123189`.

### 2.2 `FUN_120BCD1C` (VA `0x120BCD1C`) — listener/апдейт 3D

| VA | инструкция | база | бит | смысл |
|---|---|---|---|---|
| `0x120BCE86` | `mov edi,[edx+ebx+0x34]` | `edx=[ebp+4]`, `ebx=i*0x3c` | — | загрузка флагов |
| `0x120BCE8A` | `test edi,0x40` | та же | `0x40` | 2D: пропуск 3D-позиции/дистанции |
| `0x120BCEC6` | `test edi,0x80` | та же | `0x80` | гейт fade-ветки |
| `0x120BCED2` | `test edi,0x3` | та же | `0x1|0x2` | нужен day/night-бит |
| `0x120BCEEA` | `test edi,0x1` | та же | `0x1` | `fade = 1.0 − elapsed` |
| `0x120BCEFA` | `test edi,0x2` | та же | `0x2` | `fade = elapsed` |

**Важно:** `0x120BCEC6 test edi,0x80` — это **не** «3D-затухание». Дистанционный
гейт стоит выше и от `0x80` не зависит (`0x120BCE96–0x120BCEC0`: `max²`(`+0x28`)
против `(src−listener)²`, при `src_dist² > max²` → `volume=0`, `0x120BCFED`).
Ветка `0x80` лишь заменяет обычную громкость (`0x120BCFAB`, `effect×vol_b`) на
`effect×vol_b×fade` для loop+day/night. Декомпилят: `123299-123340`.

### 2.3 `FUN_120BD02C` (VA `0x120BD02C`) — play path

`rec = [this+4] + i*0x3c` (`this = manager`).

| VA | инструкция | база | бит | смысл |
|---|---|---|---|---|
| `0x120BD0C4` | `mov eax,[edx+esi+0x34]` | `edx=[edi+4]`, `esi=i*0x3c` | — | загрузка (окно elapsed) |
| `0x120BD0CC` | `test al,0x1` | та же | `0x1` | day/night: масштаб `a` |
| `0x120BD118` | `test al,0x2` | та же | `0x2` | day/night: масштаб `a` |
| `0x120BD196` | `mov eax,[edx+esi+0x34]` | та же | — | загрузка (просрочено) |
| `0x120BD19A` | `test al,0x8` | та же | `0x8` | **random interval** |
| `0x120BD1A2` | `cmp ebp,[edx+esi+0x30]` | `ebp=a(+0x2c)`, `b=+0x30` | — | условие `a<b` |
| `0x120BD26E` | `mov ecx,[edx+esi+0x34]` | та же | — | загрузка (due) |
| `0x120BD272` | `test cl,0x1` | та же | `0x1` | day/night-гейт |
| `0x120BD288` | `test cl,0x2` | та же | `0x2` | day/night-гейт |
| `0x120BD331` | `test cl,0x40` | та же | `0x40` | **2D-ветка** |
| `0x120BD336` | `test ecx,0x80` | та же | `0x80` | **loop arg (2D)** |
| `0x120BD392` | `test al,0x4` | `eax=[edx+0x34]` (edx=[edi+4]) | `0x4` | **random position** |
| `0x120BD3F9` | `test eax,0x100` | та же | `0x100` | **VAM/mono** |
| `0x120BD42B` | `test edx,0x80` | `edx=[eax+esi+0x34]` (eax=[edi+4]) | `0x80` | **loop arg (3D)** |

Расшифровка по декомпиляту `decompiled.c:123357-123543`:

- `0x8` (`123462`): при `flags&8` и `a<b`:
  `next = now + a*100 + ROUND((b−a)*100 * rand01)` (`rand01=_rand()/32768`);
  иначе `next = now + a*100`. Это **случайный интервал**, не loop.
- `0x40` (`123511`): 2D — `FUN_120BF928(handle, 0,0,0,0, -1, vol, -101,
  (flags&0x80)!=0)`; 3D-позиция не выставляется.
- `0x80` (`123513`, `123543`): логический **loop**-аргумент, который
  пробрасывается в `FUN_120BF928` (затем в `DARE_SamplePlayEx@24` /
  `DARE_SamplePlay3DEx@32` как `loop`). В 2D — `0x120BD336`, в 3D —
  `0x120BD42B`. Это **не** «3D-затухание».
- `0x4` (`123521-123533`): случайное смещение источника
  `src.xy += rand*[+0x18]*(cos,sin(rand*2π))` — **random position**.
- `0x100` (`123535-123540`): `FUN_120BF27C(handle, 2, 0)` вместо `(…,0,0)` —
  VAM/mono-параметры (`FUN_120BF27C` = обёртка `DARE_SampleSetVAMParams@12`,
  thunk `0x120D2458` → IAT `0x120F5090`; это **не** проверка sample-флагов).

## 3. Флаги DARE-сэмпла (отдельное пространство)

`FUN_120BF928` (VA `0x120BF928`) — обёртка `DARE_SamplePlay*`/`DARE_StreamPlay`:

| VA | инструкция | объект | бит | смысл |
|---|---|---|---|---|
| `0x120BF97E` | `push [edx+8*edi+8]`; `call 0x120D2494` | DARE sample handle → SampleInfo | — | `DARE_SampleGetInfo@8` в `[esp+4]` |
| `0x120BF987` | `mov edx,[esp+0x10]` | `SampleInfo+0xC` | — | поле флагов сэмпла |
| `0x120BF98B` | `test dl,0x8` | `SampleInfo+0xC` | `0x8` | **3D-сэмпл** → `SamplePlay3DEx`, иначе `SamplePlayEx` |
| `0x120BFADA` | `call 0x120C0990` | `FUN_120C0990` = `(SampleInfo&8)!=0` | `0x8` | в stream-пути: можно ли `ChannelSet3DPosition` |
| `0x120BFAC3` | `push ebx` (flags) | `DARE_StreamPlay@16` | `0x4` | stream flag: `loop` (если `param_9!=0`) |

Декомпилят: `125231-125245` (`(local_40 & 8)==0 → SamplePlayEx`), `126012-126013`
(`FUN_120C0990` возвращает `(local_38&8)!=0`), `125277-125283`
(`flags = param_9 ? 4 : 0` для stream).

- Проверка `DARE SampleInfo & 0x80` в проанализированных путях **не найдена**:
  поиск по `SampleGetInfo`-хвостам даёт только `& 0x8` (`decompiled.c:125235,
  125558,126013`). Найденные вхождения `0x80` относятся к SENV `+0x34` (это
  не доказывает отсутствия во всех путях `Client.dll`).
- `FUN_120BF27C` (`0x120BF27C`) — не флаговая проверка, а обёртка
  `DARE_SampleSetVAMParams@12`; её путать с «sampleFlags» нельзя.

## 4. Итоговая таблица битов

| бит | SENV `+0x34`? | проверка (VA) | поведение | DARE sample flag? |
|---|---|---|---|---|
| `0x1` | да | `0x120BC833`, `0x120BCB07`, `0x120BCB8C`, `0x120BD0CC`, `0x120BD272`, `0x120BCEEA` | night-only (day/night `f==1.0`); при `0x80` задаёт `fade=1−elapsed` | нет (запись SENV) |
| `0x2` | да | `0x120BC83F`, `0x120BCB1A`, `0x120BCBA3`, `0x120BD118`, `0x120BD288`, `0x120BCEFA` | day-only (`f==0.0`); при `0x80` задаёт `fade=elapsed` | нет (запись SENV) |
| `0x4` | да | `0x120BD392` | random position (±`rand*[+0x18]`, `fsincos`) | нет |
| `0x8` | да | `0x120BD19A` | **random interval** (`a<b`: `now + a*100 + rand*((b−a)*100)`) | нет |
| `0x10` | — (unverified) | прямого `test` в scheduler/play не найдено | по `p8c` — не реализовано; перепроверить отдельно (см. §10) | нет |
| `0x40` | да | `0x120BCE8A`, `0x120BD331` | 2D-ветка (без 3D-позиции/дистанции) | нет |
| `0x80` | да | `0x120BC814`, `0x120BCEC6`, `0x120BD336`, `0x120BD42B` | **loop** (loop-аргумент `SamplePlay*`); плюс гейт fade для loop+day/night | нет |
| `0x100` | да | `0x120BD3F9` | VAM/mono (`SampleSetVAMParams(handle,2,0)`) | нет |
| — | нет | `0x120BF98B` | — | **да**: `DARE SampleInfo+0xC & 0x8` = 3D-сэмпл → `SamplePlay3DEx` |
| — | нет | `0x120BFAC3` | — | **да**: `DARE StreamPlay` flags `0x4` = loop |

Константы сверены из `.data1` (float): `_DAT_12131dc8=0.0`,
`_DAT_12131dcc=1.0`, `_DAT_12131de8=0.0`, `_DAT_12131de0=1.0`,
`_DAT_12131e14=0.0`, `_DAT_12131e18=1.0`; они и есть day/night-`f` и `1.0`
для fade.

## 5. Вывод по противоречию P8-8

- P8-8 (`parity-audit-p8-2026-12-10.md` §2.8) ошибочно подписал:
  - `0x120BD19A–0x120BD226` (`0x8`) как «loop» — на деле **random interval**,
    тест на SENV-записи `+0x34` (`rec = [manager+4]+i*0x3c`), не SampleInfo.
  - `0x120BCEC6` / `0x120BD336` (`test ecx,0x80`, условный переход `je
    0x120BD33C`) (`0x80`) как «3D-затухание» — на деле
    **loop**: `0x120BD336`/`0x120BD42B` формируют loop-аргумент `SamplePlay*`,
    а `0x120BCEC6` гейтит fade для loop+day/night; 3D-дистанция считается
    отдельно (`0x120BCE96–0x120BCEC0`) и от `0x80` не зависит.
- `p8c-followup`/live верны: `0x8`=random interval, `0x80`=loop. Порту
  следовать `p8c-followup`+live (`mech c=0x80` loop, `bulk c=0x8` random).
- Источник путаницы P8-8/P8-10 — совпадающий по величине бит `0x8`, но у
  **другого объекта**: DARE `SampleInfo+0xC & 0x8` (`0x120BF98B`,
  `P8-10`: `test dl,8`) означает «3D-сэмпл», а не «loop» и не SENV-флаг.

## 6. Живые значения (`--audio-scan`, 2026-12-11)

Источник: `tools/live/gl_live_capture.exe --audio-scan --pid 20492 --out
%TEMP%\p8b9-live.txt --timeout 60`, read-only, `GoldenLand.exe` запущен; уровень
определён как `l1_1` — это **вывод** по совпадению полей `mech`/`bulk` (§7),
прямой записи имени уровня в захвате нет. Захват успешен — fallback на коммит
2026-12-10 не понадобился.
`manager=0x03e60838`, `count=4`, `camera_mode=2`, `timer_now=18197741`.

Формат строки `sound=`: `id|timer|timer_other|x|y|z|radius|vol_a|vol_b|min_dist|
max_dist|a|b|c|d` (`tools/live/gl_live_capture.cpp:1509-1512`); `c` — поле
`+0x34`, `a=+0x2c`, `b=+0x30`.

| # | id | x,y | vol_b | min,max | a | b | c | имя (по тесту) |
|---|---|---|---|---|---|---|---|---|
| 0 | 4294901763 | 7,13 | 1.0 | 4.1,63.8 | 0 | 40 | **128 (`0x80`)** | mech.wav |
| 1 | 4294901764 | 26,53 | 0.7 | 3.9,60.5 | 14 | 43 | **8 (`0x08`)** | bulk.wav |
| 2 | 4294901765 | 29,69 | 0.76 | 3.7,52.9 | 14 | 31 | **8 (`0x08`)** | — |
| 3 | 4294901766 | 86,49 | 0.7 | 3.4,50.4 | 12 | 31 | **8 (`0x08`)** | — |

Запись 0 совпадает по `vol_b/min/max/b` с `mech`, запись 1 — с `bulk`
(`tests/assets/test_audio_real.cpp:62-74`), поэтому `c`: **mech=`0x80`,
bulk=`0x08`** — подтверждает `p8c-followup`/live (`0x80`=loop, `0x8`=random
interval), а не P8-8.

Наблюдение (вне P8-B9): у loop-записи mech `a=0` в рантайме, тогда как тест ждёт
`a=25` из файла; для loop интервал не используется, поэтому на семантику `c` не
влияет.

## 7. Сравнение с портом

`src/audio/src/ambience.cpp`:

- `:66` `emitter.loop = (sound.c & 0x80u) != 0;` — **`0x80` = loop** (совпадает).
- `:68` `if ((sound.c & 0x8u) != 0 && sound.a < sound.b)` → `interval_span_ms =
  (b−a)*100`; `:74-82` `interval_ms = a*100 + round(span*r)` — **`0x8` = random
  interval** (совпадает).
- `:29-30` / `:91-92` — `0x1` = night-only, `0x2` = day-only гейты (совпадает с
  таблицей §4).
- `0x4`/`0x40`/`0x100` в `ambience.cpp` не реализованы (нет вхождений) —
  отдельный паритетный долг, вне рамок P8-B9; на `c` mech/bulk не влияет.

`tests/assets/test_audio_real.cpp:62-74` ассертит `mech.c == 0x80`,
`bulk.c == 0x08`, `mech.a/b = 25/40`, `bulk.a/b = 14/43`; живые значения для
bulk (`a=14,b=43`) совпали, порт читает те же поля `c`/`a`/`b`.

## 8. Исход

**Outcome A** — аудит-деталь P8-8 неверна (`0x8`=loop, `0x80`=3D-затухание);
порт уже реализует корректную семантику (`0x80`=loop, `0x8`=random interval,
`0x1/0x2`=day/night-гейты). Живой захват `l1_1` подтверждает `mech c=0x80`,
`bulk c=0x08`. Правки кода не требуются; `0x4`/`0x40`/`0x100` — отдельная
задача, если понадобится.

## 9. Команды

```powershell
$od="I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin\llvm-objdump.exe"
$client='I:\Games\Златогорье-2\Client.dll'
Get-FileHash $client -Algorithm SHA256
& $od -p $client | Select-String 'ImageBase'
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x120bc5a4 --stop-address=0x120bccfb $client
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x120bcd1c --stop-address=0x120bd02b $client
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x120bd02c --stop-address=0x120bd652 $client
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x120bf928 --stop-address=0x120bfb00 $client
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x120bf27c --stop-address=0x120bf340 $client
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x120d2458 --stop-address=0x120d2510 $client
& "I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin\llvm-readobj.exe" --coff-imports $client | Select-String 'Dare|SampleGetInfo|SamplePlay|StreamPlay|SampleSetVAM'
```

## 10. Остаток / open

- Бит `0x10` таблицы — прямого `test`/`&` в scheduler/play путях статически
  не найдено; в `p8c-positional-audio.md` помечен как «не реализовано».
  Оставлен `unverified` (не утверждается).
- Направление day/night (`f==1.0` = ночь) взято из `p8c-positional-audio.md`
  §(флаги) и не переопределяется здесь; для P8-B9 это несущественно.
