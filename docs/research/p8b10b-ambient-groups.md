# P8-B10b — ambient groups research

Дата: 2026-12-12. Спека: `docs/specs/2026-12-12-p8b10b-ambient-groups-design.md`.
Задача: статически зафиксировать модель group-планировщика Client ambient до
реализации (Task 4). Разбор по инструкциям; `decompiled.c` — только подсказка.

## 0. Файлы / ревизии

| Файл | SHA-256 | ImageBase |
|---|---|---|
| `Client.dll` | `FBF213B4B820E767A529556D0F7E4D29EE2202E7E39C3E49043F49D55DAB5C16` | `0x12000000` |

Инструмент: `llvm-objdump -d --x86-asm-syntax=intel --no-show-raw-insn`.
Константы прочитаны из PE (`PE32`, `.data1`) с ручным RVA→file-offset по
section headers (не `objdump -s`, который печатает не тот диапазон).

Ключевые функции:

| Функция | RVA/VA | Роль |
|---|---|---|
| `FUN_120bc5a4` | `0xbc5a4` | покадровый group-цикл |
| `FUN_120bd02c` | `0xbd02c` (size ~1572) | запуск/перенос одного источника |
| `FUN_120bdb84` | `0xbdb84` | update-обёртка: `+0x70` gate → `FUN_120bc5a4` |
| reader SENV | `0xbdbc0` | загрузка массива записей (stride `0x3c`) |
| `FUN_120be250` | `0xbe250` | stop/reset: `+0x04=0`, `+0x70=0` |
| `FUN_120be348` | `0xbe348` | start: `+0x04=1` всем, `+0x70=1` |
| `FUN_120be6c4` | `0xbe6c4` | конструктор класса |

Структура записи (stride `0x3c`): `+0x00` channel, `+0x04` next (ms),
`+0x2c` base, `+0x30` base-max, `+0x34` flags, `+0x38` group id.

## 1. Group-цикл `FUN_120bc5a4`

### 1.1 Вход

- `0x120bc5b0..0x120bc5b6`: `prev = [this+0x78] = old [this+0x74]`;
  `[this+0x7c] = 0`.
- `0x120bc5bd`: `call [0x120f52e0]` → `[this+0x74] = now` (ms-таймер кадра).
- Порог «что-то играло» `+0x7c` в конце (`0x120bcbd6` → `FUN_120c1390`,
  DARE Apply3D).

### 1.2 Сбор уникальных `+0x38` (включая `0`)

- `0x120bc93a..0x120bc9bf`: по всем записям `id = [rec+0x38]`
  (`0x120bc95e`), линейный поиск/дедуп в стек-массиве `[esp+4*n+0x40]`,
  запись `0x120bc9a2`. **Нулевого фильтра нет** — `id==0` тоже попадает в
  список уникальных (проверено: `mov esi,[eax+ebx+0x38]` затем store без
  `test`).

### 1.3 Busy-условие группы

Для каждой уникальной группы (`0x120bc9bb..`), `count` = число её записей
(`0x120bc9fd` loop). Группа считается **занятой**, если хотя бы одна её
запись удовлетворяет:

- `FUN_120bf800(rec[+0x00]) == 1` (`ChannelIsActive`):
  `0x120bca47..0x120bca57` (`cmp eax,1; je 0x120bcca5`);
- **или** `rec[+0x04] > prev` (`next > [this+0x78]`, unsigned `ja`):
  `0x120bca5d..0x120bca67` (`mov edx,[ebx+eax+4]; cmp edx,[edi+0x78]; ja …`).

> Уточнение к `p8c` §7: busy-ветка обрабатывает **все** созревшие записи
> группы (см. 1.4), а не «не более одного». «Не более одного» относится
> только к idle-ветке (1.5).

### 1.4 Занятая группа → все созревшие (`prev < next <= now`)

`0x120bcca5`/`0x120bccad..0x120bcd06`: по всем записям группы
(`cmp group, 0x120bccdf`), если

- `next > prev` (`0x120bcce9..0x120bccec`, `cmp eax,[ebp+0x78]; jbe skip`),
- `next <= now` (`0x120bccee..0x120bccf1`, `cmp eax,[ebp+0x74]; ja skip`),

→ `FUN_120bd02c(this, idx)` (`0x120bccf6`). Может сработать несколько
участников за кадр. `now`/`prev` здесь — `[this+0x74]`/`[this+0x78]`.

### 1.5 Незанятая группа → idle random pick (один участник)

`0x120bca86..0x120bcb48`:

- `V = ROUND((count + adj) * rand * C)` (`0x120bca86..0x120bcad1`),
  где `count` = число записей группы, `rand` = `_rand()` в `[0,32767]`,
  `adj` = 0.0 для `count>0` (`[4*0+0x12131dd0]={0.0,2^32}`),
  `C = *(double*)0x12131dc0`.
- Обход записей группы: участник **eligible**, если совпал `+0x38` и
  прошёл day/night gate (1.6). Счётчик `esi` инициализирован `V`; на
  каждом eligible `eax=esi; esi-=1; test eax`.
  Срабатывание, когда значение **до** декремента `== 0`
  (`0x120bcb2d..0x120bcb34`) → `FUN_120bd02c(this, idx)`, `break`
  (`0x120bcc89`).
- Итог: выбирается eligible-запись с 0-based индексом `V`; если
  `V >= #eligible` — не срабатывает никто. Т.к. `count` — общий размер
  группы (не eligible), day/night-фильтр может уменьшить число реально
  достижимых индексов.

### 1.6 Day/night gate (idle pick)

`0x120bcb03..0x120bcb2b`: запись пропускается, если

- `(flags & 1) != 0` и `time == *(float*)0x12131dcc` (`== 1.0`), **или**
- `(flags & 2) != 0` и `time == *(float*)0x12131dc8` (`== 0.0`).

`time` (`fVar6`, `[esp+0x38]`) = `[0x12131dcc]` (1.0) либо результат
`DAT_12110ef8->vtable+0xc()` (`0x120bc5c9..0x120bc5df`). Bit0 = night-only
(искл. при day=1), bit1 = day-only (искл. при night=0) — согласуется с
громкостью (`1-time` / `time`).

### 1.7 Отдельный проход `+0x38 == 0`

`0x120bcb5d..0x120bcbcd`: для записей с `group==0` **и** `next <= now`
(`cmp edi,[esi+0x74]; ja skip`, `0x120bcb7b`), без проверки `prev`, с тем
же day/night gate → `FUN_120bd02c`. Т.е. группа `0` обрабатывается и в
общем цикле уникальных групп, и в этом финальном проходе (инструкционно
подтверждено; учесть при паритете).

### 1.8 Константы

| VA | тип | значение | смысл |
|---|---|---|---|
| `0x12131dc0` | double | `3.05185094759972e-05` = **1/32767** | rand-нормализатор (`bc5a4`) |
| `0x12131dc8` | float | `0.0` | «ночь» |
| `0x12131dcc` | float | `1.0` | «день» |
| `0x12131dd0` | float[2] | `{0.0, 4294967296.0}` | int→float ROUND sign-magic |

`1/32767`, не `1/32768`: `1/32767 = 3.051850947599719e-05` — совпадает с
байтами; `1/32768 = 3.0517578125e-05` — не совпадает.

## 2. Group-ветка `FUN_120bd02c`

Вход: `this` = `ecx`, `idx` = `[esp+0x8]` (после `__thiscall` push). Смещение
`esi = idx*0x3c`. `0x120bd066..0x120bd071`: если `ChannelIsActive(rec)==1`
— выход. `next = rec[+0x04]`, `prev = [this+0x78]`, `base = rec[+0x2c]`,
`time` из `DAT_12110ef8->+0xc()` иначе `[0x12131e18]=1.0`.

### 2.1 Развилка по `next` vs `prev`

- `0x120bd095..0x120bd09c`: `cmp next,prev; jae 0x120bd262` —
  **`next >= prev` → start-ветка** (§2.4).
- иначе fallthrough — **`next < prev` → перенос/решейдул** (§2.2, §2.3).

### 2.2 Day/night-масштаб `base` (только `0 < time < 1`)

`0x120bd0a2..0x120bd164`, ворота `0x12131e14(0.0) < time < 0x12131e18(1.0)`:

- `flags & 1` (night-only): `base += ROUND((base+adj) * time * 4.0)`
  (`0x120bd0cc..0x120bd110`), `[0x12131e10]=4.0`.
- `flags & 2` (day-only): `base += ROUND((base+adj) * (1-time) * 4.0)`
  (`0x120bd114..0x120bd164`).

### 2.3 Отсечка `60000 ms` (подтверждена)

Блок `0x120bd50a..0x120bd5f8` входит, только если (`0x120bd168..0x120bd18e`):

- `group = rec[+0x38] != 0`, **и**
- `time == 0.0` (`0x12131e14`) **или** `time == 1.0` (`0x12131e18`).

Считает **min gap** по членам группы:

- init `min = now = [this+0x74]` (`0x120bd50c..0x120bd513`);
- `gap = now - member[+0x04]` (`neg; add now`, `0x120bd562..0x120bd568`),
  `if ((int)min <= (int)gap) keep else min = gap`
  (`cmp edi,esi; jle`, `0x120bd56c..0x120bd570`).

`0x120bd58a..0x120bd593`: `cmp min, 0xea60` (`60000`), `jle 0x120bd196`.
Если `min > 60000`:

- `next = now + ROUND((base + adj) * 100.0 * rand * (1/32767))`
  (`0x120bd599..0x120bd5f4`), `[0x12131e08]=100.0`, `[0x12131e00]=1/32767`;
- запись `rec[+0x04] = next`, `return` (`0x120bd5f4..0x120bd601`).

То есть отсечка — не общий «`next<prev` cutoff», а специфично: **на точной
границе день/ночь** (`time==0` или `==1`) для **групповой** записи, если
самый свежий член группы не планировался `>60 s`, первый интервал
рандомизируется в `[0, base*100]` вместо детерминированного `base*100`.

**Port mapping (Task 4):** в порте нет непрерывного `time`: `Ambience` держит
`bool day`, поэтому условие `time==0 || time==1` всегда истинно (каждый кадр
— «endpoint»), и отсечка моделируется только в групповой idle-pick
overdue-ветке (`next<prev`). Дополнительно для паритета §3: групповые записи
при первом проходе активируются «due-now» (`next = now`), а `ROUND` в обоих
местах (group pick и cutoff) — это **усечение** (FPU `fistp` при RC=`0xC00`,
truncate toward zero), а не округление к ближайшему.

### 2.4 `next < prev` без отсечки (перенос, без запуска)

`0x120bd196..0x120bd25f`, `return` без play:

- если `(flags & 8) != 0` и `base < rec[+0x30]`:
  `next = now + base*100 + ROUND(((rec[0x30]-rec[0x2c])*100 + adj) * rand *
  (1/32767))` (`0x120bd1a2..0x120bd22d`);
- иначе `next = now + base*100` (`0x120bd23d..0x120bd252`).

Единицы: `base`,`rec[0x30]` — децисекунды, `*100` → ms.

### 2.5 Start-ветка `next >= prev`

`0x120bd262..0x120bd507`:

- day/night gate (`0x120bd26e..0x120bd2a8`): `flags&1 && time==1.0` →
  `next=1; return` (`0x120bd61c`); `flags&2 && time==0.0` → `next=1;
  return` (`0x120bd604`).
- скорость `[0x12106b08+0x8c]`, длительность `rec[+0x20]` (с day/night
  масштабом), если 0 — выход (`0x120bd2aa..0x120bd2f8`).
- `flags & 0x40` → 2D `FUN_120bf928(...,0xffffff9b)`, `return`
  (`0x120bd331..0x120bd36a`).
- иначе 3D: при `flags&4` случайное смещение позиции (радиус `rec[+0x18]`,
  угол `rand01*2π`), `FUN_120bf27c` + `FUN_120bf928`, дистанционный гейт
  (`95? `), EAX `FUN_120bf7c4`, `ChannelSet3DAttributes(0x168,0x168,100)`,
  `[this+0x7c]=1` (`0x120bd36d..0x120bd507`).

## 3. `+0x04` init и mapping на `next_ms`

Факты (instruction-verified):

- **Reader** `0xbdbc0`: массив выделяется через `FUN_12003f58(size,1,0,0)`
  (Client-аллокатор `[0x12110f4c]->+4`) и затем явно зануляется
  (`rep stosd/stosb`, `0x120bdeb8..0x120bdec4`). В цикле чтения
  (`0x120bdf59..0x120be084`) пишутся поля `+0x08,+0x0c..+0x28,+0x2c,+0x30,
  +0x34,+0x38`; **`+0x04` не пишется** ⇒ после загрузки `+0x04 = 0`
  (calloc-эквивалент).
- **Stop/reset** `FUN_120be250`: `[rec+0x04] = 0` всем
  (`0x120be28a`), `[this+0x70]=0` (`0x120be25b`).
- **Start/activate** `FUN_120be348`: `[rec+0x04] = 1` всем
  (`0x120be3a8`), затем `[this+0x70]=1` (`0x120be3bb`).
- **Scheduler gate**: `FUN_120bdb84` вызывает `FUN_120bc5a4` только при
  `[this+0x70] != 0` (`0x120bdba0..0x120bdba9`). Значит первый проход
  планировщика случается **после activate**, т.е. с `+0x04 = 1`, а не `0`.
- Других писателей `+0x04` не найдено (grep `decompiled.c`: только
  `FUN_120be250`, `FUN_120be348`, `FUN_120bd02c`; host `GoldenLand.exe`
  массив не трогает — он принадлежит Client).
- Конструктор `FUN_120be6c4` инициализирует `+0x74=timeGetTime()`,
  `+0x78=timeGetTime()-100` (`decompiled.c:124098-124100`), т.е.
  `prev` при первом проходе — реальное ms-время, а не 0.

Семантика `+0x04` = абсолютная метка времени (ms), сравнимая с `now`/`prev`.
Значение `1` — sentinel «созрело/в прошлом», не «следующий интервал».

**Mapping-решение для порта (без изменения кода в этой задаче):**

- `port.next_ms` = та же абсолютная ms-метка.
- Текущая схема порта — `schedule()` на первом update: `next_ms =
  now + interval`. Это отличается от оригинала, где activate ставит
  `next_ms = 1` (due-now), и первый play зависит от `prev`/`now` и
  day/night (start-ветка или idle-pick → перенос). Практическое отличие:
  порт откладывает первый старт на один интервал; оригинал может
  сработать в первом же проходе.
- Для точного паритета (Task 4) — при activate инициализировать
  `next_ms = 1` (или `0`) и отдать решение `FUN_120bd02c`-логике
  (`next>=prev` start / `next<prev` перенос), а не `now+interval`.
  Выбор зафиксировать в Task 4 (это осознанное отклонение или паритет).

## 4. Outcome

**A** — модель group-планировщика зафиксирована по инструкциям:
уникальные `+0x38` (вкл. `0`), busy (`ChannelIsActive==1 || next>prev`),
созревшее окно (`prev<next<=now`, все участники), idle random pick
(`V=ROUND(count*rand/32767)`, 0-based eligible index, `none` при
`V>=#eligible`), day/night gate (`bit0&time==1 || bit1&time==0`),
отсечка `60000 ms` (условия, min-gap, формула) и поведение `next<prev`
без отсечки — подтверждены дизассемблером и чтением констант.

Остаётся **unverified (не блокирует parity модели):**

- точный источник/идентичность таймера `call [0x120f52e0]` (статически не
  разрезолвлен; конструктор использует `timeGetTime` для стартовых
  `+0x74/+0x78`);
- порядок событий activate (`FUN_120be348`) относительно первого update и
  точный первый play (зависит от `prev`/таймера и day/night) — механика
  ветвей pinned, календарная точка первого звука зависит от рантайма;
- host-side привязка `a,b → +0x2c,+0x30` (единицы децисекунды) — вне
  group-планировщика (см. `p8c` §4).

## 4a. Port residuals

Известные сознательные отклонения порта от оригинала (не влияют на кампанию):

- **count в group pick** — порт считает резолвящиеся эмиттеры (`Ambience::apply`
  отбрасывает нерезолвящиеся/`field7<=0`), оригинал использует сырые записи
  `SENV`. Эффекта на кампанию нет: на реальных уровнях резолвятся все записи.
- **busy = handle != 0** — порт расширяет оригинальное `ChannelIsActive==1`,
  чтобы покрыть только что поставленный/ожидающий async mixer voice (до того,
  как он станет active).

## 5. Команды проверки

```powershell
$od="...\llvm-objdump.exe"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x120bc5a4 --stop-address=0x120bcd1c "I:\Games\Златогорье-2\Client.dll"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x120bd02c --stop-address=0x120bd66c "I:\Games\Златогорье-2\Client.dll"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x120bdb80 --stop-address=0x120be150 "I:\Games\Златогорье-2\Client.dll"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x120be250 --stop-address=0x120be2b0 "I:\Games\Златогорье-2\Client.dll"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x120be348 --stop-address=0x120be3e0 "I:\Games\Златогорье-2\Client.dll"
Get-FileHash "I:\Games\Златогорье-2\Client.dll" -Algorithm SHA256
```

Чтение констант: PE section headers → RVA→file offset, `BitConverter` для
`float`/`double` по VA `0x12131dc0..0x12131e24`. Ключевой вывод:
`0x12131dc0/0x12131e00 = 3.05185094759972e-05 (1/32767)`,
`0x12131e08 = 100.0`, `0x12131e10 = 4.0`, `0x12131dc8=0.0`,
`0x12131dcc=1.0`.
