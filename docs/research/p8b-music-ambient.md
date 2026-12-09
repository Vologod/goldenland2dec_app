# P8b — Music + day/night ambient: parity research

Дата: 2026-12-09. Задача: Task 1 плана `docs/plans/2026-12-09-p8b-music-ambient.md`.
Спека: `docs/specs/2026-12-09-p8b-music-ambient-design.md` (D-120). Research only.

Источник истины — оригинальные бинарники из `I:\Games\Златогорье-2`. Всё ниже
снято инструментами, указанными в конце. Где факт не извлекается — помечено
**unverified** с проверяемым дефолтом.

## 0. Артефакты, SHA-256, ImageBase

| Файл | SHA-256 | ImageBase | Примечание |
|------|---------|-----------|------------|
| `Client.dll` | `FBF213B4B820E767A529556D0F7E4D29EE2202E7E39C3E49043F49D55DAB5C16` | `0x12000000` | основной объект исследования |
| `Server.dll` | `418E256063748F2E90DB35AE7C6ABE6EAC401FB86908CB5F27EBF565A21CC837` | `0x14000000` | дублирует регистрацию `gv_sound_*` |
| `GoldenLand.exe` | `7854019E6C0A6C2BFDE6425C5799AFCA654D174A31CDAA7A624C3E17842109FF` | `0x00400000` | host; реестр блоков LVL (`BLK_SENV`) |
| `dare.dll` | `5060B2A671619744E09B3B1FEA9354BE023A89D8759F5083DF3BDAA20D2D9A31` | `0x10000000` | DARE 3D audio (DirectSound/EAX) |

Хэши — `Get-FileHash -Algorithm SHA256`. `ImageBase` — `llvm-objdump -p`.

`Client.dll` — `coff-i386`. Секции (VA относительно ImageBase = 0):
`.text` VA `0x1000`, `.rdata` VA `0xF5000`, `.data` VA `0xF8000`
(`PointerToRawData = 0xF8000`, т.е. для `.data` **RVA == file offset**),
`.data1` VA `0x122000` (`PointerToRawData = 0x107000`).

## 1. Массив расширений `PTR_DAT_120f9040`

### Карта адресов
`PTR_DAT_120f9040` = VA `0x120f9040` → RVA `0xf9040`. Т.к. для `.data`
`RawDataPointer == VirtualAddress`, файловое смещение массива = **`0xF9040`**.

### Дамп массива (raw evidence)
`llvm-objdump -s -j .data --start-address=0x120f9040 --stop-address=0x120f9050`:

```
120f9040 a0321312 a8321312 10271212 00000000
```

Это little-endian dword-ы (VA, ImageBase `0x12000000`):

| idx | dword (VA) | RVA | Разрешённая строка |
|-----|------------|-----|--------------------|
| 0 | `0x121320A0` | `0x1320A0` | `.wav` |
| 1 | `0x121320A8` | `0x1320A8` | `.ogg` |
| 2 | `0x12122710` | `0x122710` | `` (пустая строка, первый байт `0x00`) |
| 3 | `0x00000000` | — | NULL |

Строки лежат в `.data1` (VA `0x122000`, raw `0x107000`):
`0x121320A0` → file `0x1170A0` = `.wav\0`, `0x121320A8` → file `0x1170A8`
= `.ogg\0` (подтверждено дампом: `2E 77 61 76 00 00 00 00 2E 6F 67 67 ...`).
`0x12122710` → file `0x107710` = `00 00 00 00 67 76 5F 64 ...` (первый байт 0,
далее начинается строка `gv_double_click_speed`), т.е. пустая строка-сентинел.

### Итерация (дизассемблер, `FUN_120bef2c`, RVA `0xbef2c`)
`llvm-objdump -d` на `0x120bef2c..0x120bf0d8`:

```
120befa8: mov edi, [0x120f9040]      ; edi = array[0] (".wav")
120befb1: mov dl, [edi]              ; первый символ ".wav" = '.'
120befb5: test dl,dl ; je exit
120befb9: mov edi, [0x120f9040]      ; старт первой итерации, копируется ".wav"
...копирует строку по edi в base+baselen, вызывает file-exists (vtable+4)...
120befe9: mov edi, [4*ebx+0x120f9044] ; edi = array[ebx+1]
120beff2: add ebx,1
120beff5: test al,al ; jne 0x120befc1  ; продолжать, если первый символ != 0
```

Семантика: на первой итерации копируется `array[0]` (`.wav`); затем
последовательно `array[1]` (`.ogg`); когда `edi` указывает на `array[2]`
(пустая строка), `*edi == 0`, цикл завершается. `array[3]` (NULL) не читается.

### Итог (важно — расходится с provisional спеки)
- Всего в массиве 4 dword: 3 указателя + терминирующий NULL.
- **Эффективно перебирается ровно 2 расширения, в порядке `.wav`, затем `.ogg`**.
  Третий элемент — пустая строка-сентинел конца цикла (не кандидат).
- На shipped-данных (`music.pak` содержит только `music/gl0N.ogg`): вход
  `music\GL06.wav` → срезается `.wav` → пробуется `music\GL06.wav` (нет) →
  `music\GL06.ogg` (есть). Итог тот же, но **первым пробуется `.wav`**, а не `.ogg`.
- Для ambience `sounds\ambience\grass, field\dayloop.wav` → первый же кандидат
  `.wav` существует → резолвится как WAV.
- **Departure:** спека §5 (provisional) задаёт порядок `.ogg`, `.wav`. Оригинал —
  `.wav`, `.ogg`. Task 3 должен использовать `.wav`→`.ogg`; тест из плана
  (`tried.front() == "music/gl06.ogg"`) нужно поправить на `.wav`.
  P8a research (`p8a-audio-core-sfx.md:110-112`) уже фиксировал этот же порядок.

## 2. Музыка — stream, не sample

Цепочка загрузки (Client.dll):

- `FUN_120bfba4` (RVA `0xbfba4`) — выбрать свободный id и вызвать
  `FUN_120bfc00`.
- `FUN_120bfc00` (RVA `0xbfc00`) — резолвит путь через `FUN_120bef2c`, затем
  тип по 4-му аргументу: `param_3 == 0` → тип **2**, иначе → тип **1**;
  вызывает `FUN_120c0e78(this, type, path)` (decompiled.c:125464-125470).
- `FUN_120c0e78` (RVA `0xc0e78`) — ресурс-лоадер:
  - тип **0** → `_DARE_SampleLoad@24` (VA `0x120c103d`, import idx 6);
  - тип **1** → `_DARE_StreamCreateFile@20` (VA `0x120c116b`, import idx 5);
  - тип **2** → `_DARE_StreamCreateFile@20` (VA `0x120c1208`, import idx 5).

Импортная таблица Dare.dll в `Client.dll` начинается с RVA `0xF501C`; запись
idx 5 (`[0x120f5030]`) = `_DARE_StreamCreateFile@20`, idx 6
(`[0x120f5034]`) = `_DARE_SampleLoad@24`, idx 16 (`[0x120f505c]`) =
`_DARE_StreamPlay@16` (проверено `llvm-readobj --coff-imports` и thunk-ами
`jmp dword ptr [...]`).

Музыка вызывается как `FUN_120bfba4(DAT_12110f18, "music\\about.ogg", 0)`
(decompiled.c:86753, 86757, 87710 и т.п.) — 3-й аргумент `0` даёт тип 2 →
`DARE_StreamCreateFile` → **stream**.

### `DARE_StreamPlay` call-site
`FUN_120bf928` (RVA `0xbf928`), stream-ветка (`uVar3` 1..2), decompiled.c:125283.
Дизассемблер (`0x120bfad0`):

```
120bfac2: push edx              ; arg4 = param_7 (громкость)
120bfac3: push ebx              ; arg3 = (param_9==0 ? 0 : 4)
120bfaca: push 0x1              ; arg2 = 1
120bfacc: push [ebp+8*edi+8]    ; arg1 = stream handle
120bfad0: call 0x120d24a6       ; _DARE_StreamPlay@16 ([0x120f505c])
```

Т.е. `DARE_StreamPlay(handle, 1, flags, volume)` где `flags = 4` при
`param_9 != 0`, иначе `0`. Музыкальный враппер `FUN_120bf240` (RVA `0xbf240`)
вызывает play с `param_9 = 1` → `flags = 4` (зацикливание/персистентный
стрим), громкость `arg4 = 0` с последующим фейдом. One-shot позиционные
(`FUN_120bfb60`, `param_9 = -1 → 0`) дают `flags = 0`.
**Вывод:** музыка — потоковый OGG с `flags = 4` (loop), не sample. Точное
имя бита `0x4` в DARE-API не документировано — семантика «loop» выведена из
консистентности (музыка `4`, one-shot `0`) — **частично unverified**, но
аргументы сняты точно.

## 3. Громкости и фейд

### Конфиг (defaults, Client.dll decompiled.c:1382-1386; Server.dll:2782-2786)
```
gv_sound_effect_vol = 100
gv_sound_speak_vol  = 100
gv_sound_music_vol  = 0x23 (35)
gv_sound_eax        = 1
gv_sound_fading     = 300
```

### Хранение и единицы
Настройка — целое `0..100`. `FUN_12002244` (RVA `0x2244`) пишет
`+0x88 = (float)value` и `+0x8c = (int)value` (decompiled.c:1267-1273), т.е.
`+0x8c` — то же целое; используется как громкость DARE напрямую (единицы
`0..100`, не `0..1`).

### Применение к DARE
- `FUN_120bf884` (RVA `0xbf884`) →
  `_DARE_ChannelSetAttributes@16(channel, 0xffffffff, value, 0xffffff9b)`
  (decompiled.c:125170). `value` — целое `0..100`. `0xffffffff`/`0xffffff9b`
  (-101) — предположительно «не менять»-сентинелы (точное значение **unverified**).
- `FUN_120bf240` (RVA `0xbf240`): `FUN_120bf928(play…)` затем
  `FUN_120bf43c(channel, target, fade_ms)`.
- `FUN_120bf43c` (RVA `0xbf43c`): `step = target * 0x32 / fade_ms`
  (decompiled.c:124954), `target`/`step` хранятся, текущая громкость
  ставится в 1 и затем плавно рампится. `0x32 = 50` → при ~50 тиках/сек шаг
  даёт полный переход за `fade_ms` мс. (Update-тик ≈ 20 мс.)
- `FUN_120bf2bc` (RVA `0xbf2bc`): fade-out к 0: `step = current * 0x32 /
  fade_ms`, target = 0 (decompiled.c:124880-124888); вызывается с
  `gv_sound_fading +0x8c` (decompiled.c:123901-123913) при остановке/смене
  сцены. **`gv_sound_fading` (300) — длительность фейда в мс.**
- Музыка применяется с фейдом 1000 мс при смене (decompiled.c:118207, 123574,
  123962: `FUN_120bf240(ch, music_vol, 1000)`).

### Маппинг для P8b (совпадает с пруфом)
- музыка → `gv_sound_music_vol` (default 35);
- эмбиент/эффекты → `gv_sound_effect_vol` (default 100);
- фейд переключения → `gv_sound_fading` мс (default 300).
- Линейный gain `value/100`; оригинал передаёт целое `0..100` как атрибут
  канала (не «кривую») — линейный маппинг приемлем, точная кривая DARE вне
  scope (P8d).

## 4. Эмбиент день/ночь и механизм

### Что проверено
- В `Client.dll` и `Server.dll` (декомпилят) **нет** ссылок на строки
  `dayloop`/`nightloop`/`ambience`/`SENV`, нет разбора `BLK_SENV` (поиск по
  `.local/decomp/{client,server}/decompiled.c` и по ASCII-байтам файлов).
- Строка `BLK_SENV` есть **только в `GoldenLand.exe`** (файловое смещение
  `0x51CA8`, VA `0x84CA8` — реестр имён блоков LVL рядом с `BLK_MDSC`,
  `BLK_SDSC`, `BLK_CGRP`, `BLK_DOOR`). `GoldenLand.exe` — host
  (`ImageBase 0x400000`), динамически грузит `Client.dll`/`Server.dll`
  (`LoadLibraryA`/`GetProcAddress`), прямых импортов Dare.dll нет.
- Декомпилята `GoldenLand.exe` в корпусе нет (`ExportDecomp` запускался только
  для client/server). Значит, точное место применения строк `BLK_SENV`
  (music/day/night) и политика переключения день↔ночь в host —
  **unverified** (полный RE GoldenLand.exe вне бюджета Task 1).
- В `Client.dll` есть отдельный механизм **карты** (`.dsc`-soundmap): разбор
  секций `environment`/`music`, ids в `client+0x19188`/`client+0x19170`
  (decompiled.c:118338-118372). Это глобальная карта — вне scope P8b (спека §2).

### Механизм эмбиента (проверяемое)
Наблюдаемые примитивы: потоковые каналы `DARE_StreamCreateFile` +
`DARE_StreamPlay(..., flags, ...)` (см. §2). WAV-лупы `dayloop.wav`/
`nightloop.wav` физически существуют в `sounds.pak` (только `.wav`, без
`.ogg`), поэтому ambience резолвится как WAV. Точный путь host→Client и
использование stream-vs-sample для ambience не извлечены — **unverified**;
порт использует **streamed loop** (спека §14), что даёт то же наблюдаемое
поведение (луп/фейд).

### Политика день↔ночь (unverified, provisional)
Фактор времени суток в порте уже реализован (`src/game/src/calendar.cpp:124`,
`day_night_factor`): 0.0 ночью (час <7 или ≥22), 1.0 днём (8..20), линейные
рампы на границах. Точный порог переключения эмбиента в оригинале
(host/GoldenLand.exe) не извлечён — **unverified**.
**Provisional (из спеки §10):** `day := day_night_factor(now) >= 0.5f`;
переключение эмбиента day↔night с фейдом `gv_sound_fading` мс. При факторе
строго 0/1 (ночь/день) переключение однозначно; порог 0.5 затрагивает только
рампы 7:00–8:00 и 21:00–22:00.

## 5. `BLK_SENV` 16-байтовый заголовок

Извлечён `l1_1.lvl` (`levels.pak`) и разобран вручную. Блок `BLK_SENV`
(offset `0x4BFC7`, size `436`): заголовок 16 B =
`FF FF FF FF 00 00 80 BF 00 00 80 BF 00 00 80 BF` = `i32 -1` +
`float(-1.0)×3` (соответствует `formats.md:106` — `i32, float×3`).
Далее `u32 soundCount = 4`, 3 строки:
`music\GL06.wav`, `sounds\ambience\grass, field\dayloop.wav`,
`sounds\ambience\grass, field\nightloop.wav`, затем 4 записи
(`sounds\locations\{mech,bulk,bulk,bulk}.wav` + 48 B). Payload расходуется
ровно `436/436` байт. Заголовок **непрозрачен/не используется** для
музыки/эмбиента (парсер skip 16 B) — подтверждено структурой payload.

## 6. `GoldenLand.ini` / ключи `gv_sound_*`

В shipped `GoldenLand.ini` ключей `gv_sound_*` **нет** (файл содержит только
`cl_username`, `r_windowed`, binds, `gv_pause`). Значит значения по умолчанию
берутся из кода (`Client.dll:1382-1386`, `Server.dll:2782-2786`), а не из
поставляемого ini; ini-ключи появляются только если движок их допишет.

## 7. Расхождения с provisional (для DECISIONS)

1. **Порядок расширений** — оригинал `.wav` → `.ogg` (проверено), спека §5
   provisional `.ogg` → `.wav`. Требуется поправить Task 3 (порядок в коде и
   тест `tried.front()`), интерфейс не меняется. P8a research уже подтверждал
   `.wav`→`.ogg`. **Нужна запись в `DECISIONS.md` (D-120) — Task 1 её не
   вносит (scope: только этот файл).**
2. **Порог день/ночь** — оригинал unverified (host); provisional `0.5`
   сохраняется без изменений (расхождения с оригиналом не установлено).
3. Музыка = stream (`DARE_StreamCreateFile`), loop через `flags=4` — совпадает
   со спекой §6/§7 (loop).

## 8. Команды (raw evidence)

```powershell
$tools="I:\goldenland2dec\.local\toolchains"; $od="$tools\llvm-mingw-20261006-ucrt-x86_64\bin\llvm-objdump.exe"
Get-FileHash "I:\Games\Златогорье-2\Client.dll" -Algorithm SHA256
& $od -p "I:\Games\Златогорье-2\Client.dll"                       # ImageBase 12000000, coff-i386
& "$tools\llvm-mingw-20261006-ucrt-x86_64\bin\llvm-readobj.exe" --sections "I:\Games\Златогорье-2\Client.dll"
& $od -s -j .data --start-address=0x120f9040 --stop-address=0x120f9050 "I:\Games\Златогорье-2\Client.dll"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x120bef2c --stop-address=0x120bf0d8 "I:\Games\Златогорье-2\Client.dll"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x120bf928 --stop-address=0x120bfb60 "I:\Games\Златогорье-2\Client.dll"
& "$tools\llvm-mingw-20261006-ucrt-x86_64\bin\llvm-readobj.exe" --coff-imports "I:\Games\Златогорье-2\Client.dll"
```

- Декомпилят: `.local/decomp/client/decompiled.c`, `.local/decomp/server/decompiled.c`.
- Блоки LVL / hashes: `glpak.exe list "I:\Games\Златогорье-2" --archive music.pak`
  (только `music/gl0N.ogg`), `--archive sounds.pak` (`.../dayloop.wav`,
  `.../nightloop.wav`), `glpak.exe extract ... --file levels/lvl/l1_1.lvl`.

## 9. Unverified / открытые пункты

- Точное место и способ применения строк `BLK_SENV` (music/day/night) в host
  `GoldenLand.exe` (нет декомпилята) — **unverified**. Проверено: в
  Client/Server нет `SENV`/`dayloop`/`ambience`; `BLK_SENV` есть только в
  GoldenLand.exe.
- Точная политика переключения день↔ночь (порог фактора) — **unverified**;
  provisional `>= 0.5` (спека §10).
- Семантика бита `0x4` в `DARE_StreamPlay` — «loop» выведен из поведения
  (музыка `4`, one-shot `0`); точное имя аргумента DARE не документировано.
- Семантика сентинелов `0xffffffff`/`0xffffff9b` в `DARE_ChannelSetAttributes`
  — точное значение **unverified**; громкость идёт 3-м аргументом (int 0..100).

## 10. Интеграция в `glgame` (Task 8)

Проводка не добавляет новых фактов об оригинале, только использует
установленные выше значения:

- **Порядок расширений** (Task 3/§1): резолвер перебирает `.wav` → `.ogg`
  (оригинал, §1/§7.1); shipped-музыка `music/gl0N.ogg` находится вторым
  кандидатом, ambience `dayloop.wav`/`nightloop.wav` — первым.
- **Громкости/фейд** (Task 5–7/§3): `gv_sound_music_vol=35` → music gain
  `35/100`; `gv_sound_effect_vol=100` → ambient gain `1.0`;
  `gv_sound_fading=300` мс → fade переключения эмбиента день↔ночь.
  Читаются через `gl::core::Config::get_int`, дефолты — оригинальные.
- **День/ночь** (Task 7/§4): `day := day_night_factor(calendar_.now()) >= 0.5`,
  применяется на загрузке уровня и пересчитывается каждый кадр; порог
  provisional.
- **Источник данных** (Task 2/§5): `level_->level().environment`
  (`LvlEnvironment`: `music`, `day_ambient`, `night_ambient`) из `BLK_SENV`;
  16-байтовый заголовок по-прежнему не используется.
- **Жизненный цикл:** `Soundscape` создаётся после `AudioDevice` в
  `init_audio()`; `stop()` при смене/загрузке уровня и на выходе из
  интерактивного цикла; `update()` (выгрузка отретраенных голосов) — каждый
  кадр. При `--no-audio`/screenshot `soundscape_` остаётся null.
