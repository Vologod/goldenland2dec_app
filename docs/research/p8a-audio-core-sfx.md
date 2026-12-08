# P8a — Audio core + SFX (research)

Дата: 2026-12-08. Подпроект P8a (D-119). Источник истины — оригинальные
бинарники и данные из `I:\Games\Златогорье-2`; все факты ниже сняты
указанными инструментами (Ghidra headless / `llvm-objdump` / `glpak`).

## 1. Файлы и хэши (SHA-256)

| Файл | SHA-256 |
|---|---|
| `dare.dll` | `5060B2A671619744E09B3B1FEA9354BE023A89D8759F5083DF3BDAA20D2D9A31` |
| `Client.dll` | `FBF213B4B820E767A529556D0F7E4D29EE2202E7E39C3E49043F49D55DAB5C16` |
| `Server.dll` | `418E256063748F2E90DB35AE7C6ABE6EAC401FB86908CB5F27EBF565A21CC837` |
| `third_party/stb/stb_vorbis.c` (вендор) | `97A8FEBC738E6A29FAFC8D8BC557C7F17AD3DB7BA6544485F59395CC6008B764` |

`Client.dll` — 32-bit PE, `ImageBase = 0x12000000` (VA→RVA = VA − `0x12000000`).
`Server.dll` — 32-bit PE, `ImageBase = 0x140000000` (VA→RVA = VA − `0x140000000`).

## 2. Звуковой бэкенд оригинала — `Dare.dll`

`llvm-objdump -p Client.dll` показывает таблицу импорта `DLL Name: Dare.dll`
с символами (stdcall, декорированные `@N`):

- `_DARE_Init@16`, `_DARE_Free@0`, `_DARE_Start@0`, `_DARE_Stop@0`
- `_DARE_SampleLoad@24`, `_DARE_SampleFree@4`, `_DARE_SamplePlayEx@24`,
  `_DARE_SamplePlay3DEx@32`
- `_DARE_StreamCreateFile@20`, `_DARE_StreamPlay@16`
- `_DARE_MusicHandleEvents@0`, `_DARE_MusicStop@0`, `_DARE_MusicFree@0`
- `_DARE_Set3DPosition@16`, `_DARE_Get3DPosition@16`, `_DARE_Set3DFactors@12`,
  `_DARE_SetEAXParameters@16`

Вывод: `Dare.dll` — 3D-аудио движок с привязкой к DirectSound/EAX (позиционные
источники, 3D-факторы, EAX-параметры). Порт его не использует (DRM/нативные
DLL), а воспроизводит те же данные через SDL2 audio (D-119).

## 3. `D_PlaySound` (`0x1000007`)

- Натив `D_PlaySound` = ID `16777223` = `0x1000007`, `Server.dll` handler
  RVA `0x3fcec` (арность 1, тип аргумента 3 = строка; возврат `0.0`);
  handler вызывает `FUN_1404345c(DAT_14088de8, arg0)`. Источник:
  `docs/research/p3-vm-natives-server.md`, Ghidra headless dump.
- `FUN_1404345c` (VA `0x1404345c`, RVA `0x4345c`, size 377;
  `.local/decomp/server/decompiled.c`): очищает поле `this+0x1bc` и копирует
  туда `arg0`, **срезав завершающее расширение**: если длина строки > 3 и
  `arg0[len-4] == '.'`, байт `'.'` заменяется на `'\0'`, затем строка
  копируется в объект диалога. Т.е. в объект диалога имя сохраняется без
  `.xxx` (4 символа), а префикс пути добавляет клиент.

## 4. Реальные аргументы `.cs` и фактический файл

`glpak disasm-cs "scripts/dialogs/zlato_czen_1/l28.p147_gmansut.d147.age.cs"`
(другой дамп: `scripts.pak`):

```
func | -1 -1 | 16777223 D_PlaySound(181)
str  | "Gmansut\\v_hranilishe.ogg"
func | -1 -1 | 16777223 D_PlaySound(244)
str  | "Gmansut\\konechno.ogg"
func | -1 -1 | 16777223 D_PlaySound(263)
str  | "Gmansut\\ty_eshe_ne_dogadasja.ogg"
```

Аргумент — виртуальный путь **с расширением** и без префикса, вида
`Gmansut\v_hranilishe.ogg`. Реальный файл (`glpak list sounds.pak`):
`sounds/dialogs/gmansut/v_hranilishe.ogg` существует (всего в `dialogs/`
0 файлов `.wav` — только `.ogg`).

## 5. Пути в `Client.dll` (литеральные строки)

Сканирование ASCII-строк `Client.dll` (файл-офсет / VA):

- `sounds\dialogs\%s.wav` — VA `0x1212e788` (файл-офсет `0x113788`);
  строка используется в клиентской функции, форматирующей путь диалоговой
  озвучки из имени без расширения (decompiled.c:105038,
  `s_sounds_dialogs__s_wav_1212e788`).
- `sounds\ui\...` — без расширения, например `sounds\ui\click`,
  `sounds\ui\inventory_okcancelclic...`, `sounds\ui\panel_mainmenu` и т.п.
  (клиент выбирает их по действиям UI; это P8d).
- `music\about.ogg`, `music\titles.ogg`, `music\snowin_winter.ogg`,
  `music\gl04` … — музыка/эмбиент с `.ogg` (P8b).

Замечание о расширении: клиентский литерал диалога добавляет `.wav`, но в
поставляемом `sounds.pak` диалоговая озвучка лежит **только в `.ogg`** (0
`.wav` под `dialogs/`). Поэтому порт резолвит имя не по одному расширению, а
перебором: точное имя, затем `.wav`, затем `.ogg` (см. §7). Это совместимо с
наблюдаемым клиентским литералом и фактическими данными.

## 6. Форматы и объёмы данных

Извлечено `glpak extract` и проверено заголовками:

- `sounds/sunduk.wav`: 56 250 байт; `RIFF`/`WAVE`, `fmt ` `audioFormat=1`
  (PCM), `channels=1` (mono), `sampleRate=44100`, `bits=16`.
- `music/gl06.ogg`: 1 720 741 байт; магия `OggS`, присутствует заголовок
  `vorbis` (Ogg Vorbis).

`glpak info` / `glpak list`:

- `sounds.pak` = **1 857** файлов = **915 WAV + 942 OGG** (включая
  `sounds/dialogs/**` OGG, `sounds/ambience/**` WAV, `sounds/ui/**`).
- `music.pak` = **21** файл, все `.ogg` (`music/gl06.ogg` и др.).

## 7. Правило резолва P8a (`SoundBank`)

Применяется в `src/audio/src/sound_bank.cpp`:

1. Нормализовать путь (VFS-регистронезависимо, `\`→`/`).
2. Если путь начинается с `sounds/` или `music/` — использовать как есть.
3. Иначе — префикс `sounds/dialogs/` (`D_PlaySound` = диалоговая озвучка).
4. Если в имени уже есть `.wav`/`.ogg` — загрузить ровно этот путь.
5. Иначе перебрать `<base>.wav`, затем `<base>.ogg`.
6. Иначе — `nullptr` (warning), воспроизведения нет.

`D_PlaySound` передаёт имя в `SoundBank::get` как есть; для реальных скриптов
аргумент уже содержит `.ogg`, поэтому резолв попадает точно в
`sounds/dialogs/<arg>`.

## 8. `BLK_SENV` (для P8b, музыка/эмбиент)

Парсер `src/assets/src/lvl.cpp` (`validate_environment`), формат из
`docs/research/formats.md`:

- 16-байтовый заголовок: `i32`, `float×3`.
- `u32 soundCount`.
- **3 строки**: музыка (`music\...`) и day/night ambience.
- Далее `soundCount` записей позиционных источников: строка-путь + 48
  байт параметров.

P8a эти данные не воспроизводит (только `D_PlaySound` one-shot); зацикливание
и эмбиент — P8b.

## 9. Вывод

- `D_PlaySound` = диалоговая озвучка, аргумент — путь с расширением без
  префикса (`Gmansut\v_hranilishe.ogg`); фактический файл
  `sounds/dialogs/gmansut/v_hranilishe.ogg`.
- Оригинал: `Server.dll FUN_1404345c` срезает `.xxx`; `Client.dll` строит путь
  `sounds\dialogs\...` (+ литерал `%s.wav`); реальные диалоговые ассеты — OGG.
- Порт: резолв `<arg>` относительно `sounds/dialogs/`, с перебором расширений
  (точное, `.wav`, `.ogg`) — воспроизводит фактические `.ogg` файлы.
- Бэкенд — SDL2 audio (`AudioDevice`) + вендоренный `stb_vorbis` + собственный
  WAV PCM декодер; данные читаются из `sounds.pak`/`music.pak` через VFS.
