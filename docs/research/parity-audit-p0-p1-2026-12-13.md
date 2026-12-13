# Parity audit P0–P1 (assets/render) — re-verification

Дата: 2026-12-13. Спека: `docs/specs/2026-12-13-parity-audit-p0-p1-design.md`.
Задача 1 плана: PAK / VFS / cp1251 (P0-1…P0-6). Режим: read-only research,
production-код не менялся; данные игры не коммитятся (только counts/hash/пути).

Метод: статика `GoldenLand.exe` (`llvm-objdump`, `llvm-strings`,
`llvm-readobj`), полный data-sweep по 16 архивам (`glpak`), текущий код порта
(`pak.cpp`, `vfs.cpp`, `cp1251.cpp`) и unit-тесты. Регистр в evidence —
фактический; `RVA = VA − ImageBase` (`.text` у `GoldenLand.exe`:
`PointerToRawData == VirtualAddress == 0x1000`, поэтому file-offset = RVA).

## 0. Файлы / ревизии

| Файл | SHA-256 | ImageBase | Размер |
|---|---|---|---|
| `GoldenLand.exe` | `7854019E6C0A6C2BFDE6425C5799AFCA654D174A31CDAA7A624C3E17842109FF` | `0x00400000` | 372 736 |
| `Client.dll` | `FBF213B4B820E767A529556D0F7E4D29EE2202E7E39C3E49043F49D55DAB5C16` | `0x12000000` | 1 331 200 |
| `Server.dll` | `418E256063748F2E90DB35AE7C6ABE6EAC401FB86908CB5F27EBF565A21CC837` | `0x14000000` | 589 824 |

Примечание: brief указывал `Server.dll ImageBase 0x10000000`; фактически
`0x14000000` (`llvm-readobj`/`llvm-objdump -p`), что совпадает с `FUN_140…`
в существующем research. Для P0-1…P0-6 `Server.dll` не используется.

### `Data/*.pak` SHA-256 (16 архивов)

| SHA-256 | Архив |
|---|---|
| `3094DD15B99AC3C0167F7D1F8C7761DB0E787544FB9EB01A85082C852278C737` | `engineres.pak` |
| `1274EA8BB071E3E333FFBA2B59F265C9BDFCFD4A93C5BF30846C3336998DA255` | `engineres.update.3.pak` |
| `37BF69C8351556486762399048915D4A03BB83949CD5EDBD50A3D162C234B9E0` | `items.pak` |
| `6BDAD0451BA0F597ED24735A4221963FF7DB05A46996448FBBD680D49946022A` | `items.update.3.pak` |
| `CDA3A13D4616E958E0381D06FBD37FC5BCEA289B8C08770560F1B0E240767614` | `levels.pak` |
| `7A502A9B99D10E14D47211ECB2BCD51D4F6740401676249A51DC88F31DEAE63D` | `levels.update.3.pak` |
| `6A5B8A2F944D62DE45E97B783D9BC118AB8A124F27BB336E9830E894EED0015A` | `magic.pak` |
| `9C28E57B7C186FD71249A49AF307ABCBE902494623AF661EB0F2C2C80745F3CE` | `music.pak` |
| `5392CA119FAE6695D9C3B484ACCA230491E799CE2D99A94E71EB7D22C930FCA1` | `persons.pak` |
| `25C2CF44DC3B45B6A1CC5CF0FF768EFA9B4B76032FA590BC99018E6DAA5AAB46` | `scripts.pak` |
| `AE78D43B9EBA3790E44E5075537F8A52D07AE6C8CBF2489F300FBAE769C2A763` | `scripts.update.3.pak` |
| `F1C9110C4FCFEFB0B37ADA7B99454289C57D259003970CF6382C1E68992E69BF` | `sdb.pak` |
| `B786E031707B5288A04F73D57AC8376F2241C92E01166AF2AFD1833932144F75` | `sdb.update.3.pak` |
| `FD0F05012326FE71EC7F246080A0BC826D984BCF3FBE5590C0206E901F8BF5A6` | `sounds.pak` |
| `796787787822F26B6C340C62EF4C75644D359C8AAF743A7697C9C67A813A328D` | `sounds.update.3.pak` |
| `95FC162A6DF906908160779F748CED235E4A028C7E7320E901E5289EB579DF96` | `wear.pak` |

## 1. Data sweep (16 архивов)

`glpak info` (FAT count / тип):

| Архив | FAT entries | Тип | mode 0 | mode 1 | mode≠0,1 |
|---|---:|---|---:|---:|---:|
| `engineres.pak` | 1041 | base | 426 | 615 | 0 |
| `engineres.update.3.pak` | 20 | update 3 | 9 | 11 | 0 |
| `items.pak` | 3786 | base | 29 | 3757 | 0 |
| `items.update.3.pak` | 1 | update 3 | 0 | 1 | 0 |
| `levels.pak` | 10111 | base | 734 | 9377 | 0 |
| `levels.update.3.pak` | 6 | update 3 | 0 | 6 | 0 |
| `magic.pak` | 258 | base | 8 | 250 | 0 |
| `music.pak` | 21 | base | 21 | 0 | 0 |
| `persons.pak` | 5212 | base | 357 | 4855 | 0 |
| `scripts.pak` | 4485 | base | 612 | 3873 | 0 |
| `scripts.update.3.pak` | 560 | update 3 | 0 | 560 | 0 |
| `sdb.pak` | 45 | base | 2 | 43 | 0 |
| `sdb.update.3.pak` | 7 | update 3 | 0 | 7 | 0 |
| `sounds.pak` | 1857 | base | 1652 | 205 | 0 |
| `sounds.update.3.pak` | 1 | update 3 | 0 | 1 | 0 |
| `wear.pak` | 6830 | base | 0 | 6830 | 0 |
| **Итого** | **34241** | | **3850** | **30391** | **0** |

- `glpak list` (merged VFS view): **33662** строк.
- `glpak extract --all`: `extracted 33662 file(s)`, **0 ошибок**.
- Per-archive extract: счётчики совпали с FAT для всех 16 архивов
  (`extracted N file(s)`, `N == FAT entries`), 0 ошибок.
- Overlay: `34241 − 33662 = 579` имён перекрыто; сумма коллизий
  base↔`update.3` по 6 патчам = **579** (`engineres` 7, `items` 1,
  `levels` 5, `scripts` 559, `sdb` 7, `sounds` 0), из них с иным
  `uncompressed_size` — 30 (`sdb` 7/7, `levels` 4/5, `scripts` 18/559,
  `engineres` 1/7). Overlay влияет на данные.
- Имена в FAT: 34241/34241 — ASCII (`0x80..0xFF` = 0), 34241/34241 — lowercase
  (A–Z = 0), 34241/34241 — разделитель `\`; дубликатов внутри архива — 0;
  `max name_len = 87`, `max uncompressed size = 30 790 036` (`levels.pak`).

## 2. P0-1…P0-6

| ID | Evidence (RVA / data / test) | Статус | Пробел |
|---|---|---|---|
| P0-1 PAK magic/count/FAT | `GoldenLand.exe` RVA `0xd6ac`: `cmp edx,'PAK '` (`0xd6f0`), second dword `== 0` (`0xd71a`), `count` u32 (`0xd728`); FAT loop RVA `0xd84c`: per entry `u32 name_len` + name + `u32 size` + `u32 offset`. Data: 16/16 архивов, 34241/34241 entries разобраны, extract counts = FAT. Port `pak.cpp:124-217`; `test_pak.cpp:124-263` (28/28 зелёные). | **verified** | — |
| P0-2 payload `mode==0` raw / иначе zlib | Payload reader `GoldenLand.exe` RVA `0xdb2c`: read `mode` (`0xdbd3`), `test edx,edx; jne` (`0xdbe7`): `mode==0` → raw `ReadFile(size)` (`0xdbef`); `mode!=0` → `stored` u32 (`0xdc1f`) + inflate до `size` (`0xdc2c…`). Data: mode0=3850, mode1=30391, other=0; extract 33662/33662 без ошибок. Port `pak.cpp:230-247` (memory) / `258-278` (file); `pak.hpp:13`. | **verified** | — |
| P0-3 дубликаты/лимиты | Оригинал не валидирует: duplicate name не отвергается (hash-insert/assign `0x40358c`, для равного приоритета остаётся первый), overlaps/`name_len`/`count`/`size` не проверяются (name читается в stack-буфер кадра `0xA8` при `+0x28`, т.е. практический предел ≈128 B). Port отвергает duplicates/overlaps и вводит лимиты (`pak.cpp:53-108`, `:134`, `:140-151`, `:151`; `kMaxEntrySize=512 MiB`). Data: 0 дубликатов, 0 перекрытий, max name_len 87, count ≤ 10111, size ≤ 30 790 036 → строгость порта на корпусе не срабатывает. | **partial** | На malformed-архивах поведение расходится: оригинал молча перезаписывает/читает, порт возвращает `format`. Защитные лимиты — решение порта, не оригинал. |
| P0-4 VFS precedence loose → update.N → base | Mount: `0x40e404` сканирует `<dir>\*.pak` (`%s\%*%s` + `.pak`, `0x40e435`), вызывается с `"Data"` (`0x42cbf2`). Priority: base = 0, `*.update.N.pak` → `atoi(N)` (`0x40d743…0x40d7d9`); duplicate name: заменяется только если new priority > existing (`0x40d9f4`, `0x40358c`=assign). Loose-first resolve `0x40da80`: `FindFirstFileA` на виртуальный путь → return 2 раньше pak-lookup (`0x40daa2…0x40db00`). Data: 579/579 overrides совпали с моделью `higher N wins`; merged = 33662. Port `vfs.cpp:20-35` (`update_number`), `97-144` (sort/overlay), `131-142`, `148-175`; `test_vfs.cpp:74-100`, `148-201`. | **verified** | Loose-поиск в `game_dir/Data` и `*.pak` вне `Data` — расширения порта; ядро (loose > pak, update.N > base, higher N wins, глобальный overlay по имени) подтверждено. |
| P0-5 casefold / `\`→`/` | Оригинал: lookup-ключ lowercased ASCII (`strlwr`-подобный `0x437925` на буфере перед map-lookup `0x40dae2`); сравнение в map — побайтовое (`0x40358c`/`0x4031c4`), без Unicode/`/`-нормализации; имена хранятся как есть. Data: 34241/34241 имён — lowercase ASCII с `\`, 0 не-ASCII/uppercase → `strlwr` на корпусе эквивалентен. Port `cp1251.cpp:145-180` (UTF-8/cp1251 casefold + `\`→`/`); `test_cp1251.cpp:31-54`, `test_pak.cpp:179-184`. | **partial** | ASCII-casefold подтверждён оригиналом; Unicode/cyrillic-casefold (D-011), `\`→`/` и слизни — расширения порта. На корпусе расхождений 0/34241, но это не побайтовое поведение оригинала. |
| P0-6 cp1251 → UTF-8 | Таблица `cp1251.cpp:6-23`: 128/128 значений совпали с Windows CP1251 (`GetEncoding(1251)`), включая `0x98 → U+0098` (diffs=0). `test_cp1251.cpp:15-70` (Cyrillic/Ёё€№/round-trip/`?`); реальные cp1251-строки (P3-18, `test_real_data`/dialogs) декодируются. | **verified** | — |

## 3. Детали по пунктам

### P0-1 — PAK header/FAT
`GoldenLand.exe` `0xd6ac` (RVA) — `__thiscall` открытия архива: `CreateFileA`,
`ReadFile` 4 B → `cmp edx, 0x204B4150` (`'PAK '`), ещё 4 B → `test edx,edx`
(нулевой second word, `0x40d71a`), затем 4 B `count`. FAT-регистрация
(`0xd84c`) читает на запись: `u32 name_len`, `name[name_len]`, `u32 size`
(uncompressed), `u32 offset` (payload). Порт (`pak.cpp:124-156`,
`177-217`) читает ровно эти поля; `pak_entry`/FAT совпали на всех 16 архивах.
Пример `items.update.3.pak`: `count=1`, `name_len=44`, `size=39096`,
`offset=68` (= `8+4+4+44+4+4`), `mode=1`, `stored=1902`.

### P0-2 — payload
Payload-reader `GoldenLand.exe` `0xdb2c` (RVA): по `offset` читается
`mode:u32`; `mode==0` → `ReadFile(size)` (raw); иначе читается `stored:u32` и
zlib-поток разворачивается до `size` (chunked inflate `0x430184`/`0x4302bc`;
`ReadFile` по `0x4000`). Это ровно портовая ветка «`compressed==0` → raw,
иначе zlib». Sweep: 30391 zlib + 3850 raw, других mode нет; полная
распаковка — 33662 файлов, 0 ошибок.

### P0-3 — duplicates/limits
Оригинальный загрузчик не является валидатором: name-len читается в
фиксированный stack-буфер (`sub esp,0xA8`, name в `[esp+0x28]`, NUL по
`[esp+len+0x28]`) без проверки границ; `count`/`size` используются как есть
(аллокация `count*12` / `size`). Дубликат имени в map даёт assign (`0x40358c`)
под правилом приоритета (для равного приоритета — первый). Порт, наоборот,
отвергает duplicate/overlap/oversized/truncated (`pak.cpp:53-108`,
`:134`, `:140-151`, `:188`, `:196`, `:204`) и имеет `kMaxEntrySize=512 MiB`.
На реальном корпусе всё ниже лимитов и без дублей — поведение эквивалентно;
на синтетических повреждённых архивах порт строже. Это осознанная
robustness-политика порта, не поведение оригинала.

### P0-4 — VFS precedence
Статически подтверждено:
1. **base vs update.N.** Функция `0x40d6ac` после чтения `count` ищет `.` в
   имени файла; если после точки идёт `update` — берёт следующий `.`, парсит
   `atoi` → `N`, иначе приоритет 0 (`0x40d743…0x40d7d9`). Регистрация FAT
   (`0x40d9f4`) заменяет запись по имени только при `new_priority >
   existing_priority` → **update.N перекрывает base, больший N перекрывает
   меньший**.
2. **Все `*.pak` глобально.** `0x40e404` сканирует `<dir>\*.pak`
   (`FindFirstFileA`) и регистрирует каждый; вызывается с `"Data"`
   (`0x42cbf2`). Overlay — по имени, не по «своему» base-архиву.
3. **loose > pak.** `0x40da80` при флаге `al==0` сначала делает
   `FindFirstFileA(виртуальный путь)`: если файл существует и не каталог →
   `return 2` (loose); иначе lowercased-lookup в pak-map → `3`, иначе `4`.
   То есть loose-файл предпочтительнее pak.

Порт (`vfs.cpp:97-144`) сортирует архивы по `priority` (base 0,
update `1000+N`) и перезаписывает `index_[key]` в этом порядке; loose
проверяется первым (`read`, `151-175`). Данные: ровно 579 имён перекрыто
патчами, 30 из них с другим размером — модель «higher N wins» воспроизводит
ожидаемый overlay. Расширения порта: скан `game_dir` (не только `Data`) на
`*.pak` и loose-файлы, а также loose из `game_dir/Data`.

### P0-5 — casefold / разделители
Оригинал перед pak-lookup вызывает `0x437925`, которая при C-locale
понижает только ASCII `A–Z` на месте; затем `0x403728`/`0x4031c4` сравнивает
строки побайтово. Unicode/cyrillic-casefold и `\`→`/` в оригинале не
обнаружены. Все 34241 имён в FAT — lowercase ASCII с `\`, поэтому
портовая нормализация (`cp1251.cpp:145-180`) даёт тот же результат на
корпусе (0 расхождений), но является расширением (принимает `A/B` и
UTF-8/cp1251-регистр).

### P0-6 — cp1251
Таблица порта точно равна Windows CP1251 на всём диапазоне `0x80..0xFF`
(128/128, diffs=0), включая неопределённый `0x98 → U+0098`. `cp1251_to_utf8`
корректен (unit 28/28), реальные cp1251-строки (SDB/CS/SEF, P3-18)
декодируются; обратное преобразование даёт `?` для непредставимых символов
(unit).

## 4. Команды проверки (выполнено)

```powershell
$gd="I:\Games\Златогорье-2"
Get-FileHash "$gd\GoldenLand.exe","$gd\Client.dll","$gd\Server.dll" -Algorithm SHA256
Get-ChildItem "$gd\Data\*.pak" | Get-FileHash -Algorithm SHA256
build\bin\glpak.exe info $gd
build\bin\glpak.exe list $gd   # 33662 строк
build\bin\glpak.exe extract $gd --all --out "$env:TEMP\gl-full"   # extracted 33662 file(s)
build\bin\glpak.exe extract $gd --archive <name> --out ...         # 16/16, counts = FAT
build\bin\gl_assets_tests.exe --test-case="*cp1251*,*VFS*,*PAK*" --success  # 28/28, 151/151
```

## 5. Open questions / concerns

- **P0-3:** расхождение на malformed-входе (оригинал не валидирует, порт
  отвергает). Отдельная задача не заводится: реальный корпус 0/N; это
  robustness-политика (см. `pak.cpp` комментарии отсутствуют, поведение —
  выбор порта). Если нужен побайтовый parity на битых архивах — backlog.
- **P0-5:** Unicode/cp1251-casefold (D-011) и `\`→`/` — расширения порта;
  оригинал делает только ASCII-lowercase и использует `\`. На корпусе
  эквивалентно.
- **P0-4:** точные пути loose-поиска оригинала = виртуальный путь от cwd;
  порт дополнительно сканирует `game_dir/Data` и `game_dir` на `*.pak`.
  Не влияет на retail-данные.
- **ImageBase `Server.dll`** — `0x14000000`, а не `0x10000000` из brief.
- Повторных live-замеров не требовалось (статика + полный data-sweep
  достаточны для P0-1…P0-6).

## 6. Files changed / commit / encoding

- Создан `docs/research/parity-audit-p0-p1-2026-12-13.md` (этот файл).
- Обновлён `docs/research/parity-matrix.md` — строки P0-1…P0-6.
- Production-код и тесты не менялись.
- Кодировка UTF-8 без BOM, `nul=0`; проверка — `nul=0`, `bom=False`.
- Commit: см. `git log -1` (сообщение `docs: audit P0-1..P0-6 (PAK/VFS/cp1251)`).

---

# Задача 2: CSX / SDB / ITM / images (P0-7…P0-13)

Дата: 2026-12-13. Режим: read-only research; production-код и тесты не
менялись; данные игры не коммитятся (только counts/hash/пути). Метод:
статика `Client.dll` / `GoldenLand.exe` (`llvm-objdump`, `llvm-strings`,
`llvm-readobj`), полный corpus-sweep по всем 16 архивам, текущий код порта
(`csx.cpp`, `sdb.cpp`, `itm.cpp`, `image.cpp`) и unit/real-тесты. Пиксельная и
байт-в-байт сверка CSX сделана временным стендом вне репозитория
(`%TEMP%\p0audit\tool.cpp`, линкуется с `build\libgl_assets.a`), который
независимо реализует алгоритм из дизассемблера и сравнивает с портом; в
репозиторий не добавлен.

## Данные / ревизии

`Client.dll` `FBF213B4…5C16` (ImageBase `0x12000000`), `GoldenLand.exe`
`7854019E…09FF` (ImageBase `0x00400000`) — те же, что в Задаче 1.

## 1. Data sweep (per-archive, суммы по 16 архивам)

`glpak list <gd> --archive <name>` по каждому архиву (не merged-вид):

| Тип | Всего по архивам | заявлено | Сверка |
|---|---:|---:|---|
| `.csx` | **19 705** (пустых 1) → **19 704 непустых** | 19 704 | ✔ (19705 − 1 пустой) |
| `.bmp` | 2 960 (из них `items.pak` = **1 938**) | 1 938 | ✔ (`items.pak` ровно 1938; 2960 — сумма по всем) |
| `.sdb` | **315** | 315 | ✔ |
| `.itm` | **1 848** | 1 848 | ✔ |
| `anim_*.csx` | **84** | 84 | ✔ |

Merged VFS-вид (`glpak list`): `csx=19698`, `bmp=2959`, `sdb=306`,
`itm=1848`. Разница с per-archive — overlay патчей: `csx` 7
(`engineres.update.3`), `sdb` 9 (`sdb.update.3` 7 + `levels.update.3` 2),
`bmp` 1 (`items.update.3`). Пустой CSX — один:
`levels\pack\tl41\bitmaps\minimap.csx` (size 0), что и даёт «19 704
непустых» из `formats.md`.

## 2. P0-7…P0-13 — таблица

| ID | Evidence | Статус | Пробел |
|---|---|---|---|
| P0-7 CSX заголовок/палитра/transparent | Декодер в `Client.dll`: строка `.csx` @ VA `0x12123be4` (file `0x108be4`, `.data1`; RVA `0x123be4`). Загрузчик VA `0x120061f4` (RVA `0x61f4`): читает `u32 color_count` (`0x120062d9`), `u32 transparent_color` (`0x12006304`), палитру `color_count*4` (`0x1200636d`), `u32 width` (`0x12006433`), `u32 height` (`0x12006470`), `height` `u32` row-offsets (`0x12006548`), `u32 compressed_size` (`0x12006689`), затем RLE. Настройка прозрачности VA `0x12006cb4` (RVA `0x6cb4`). Corpus 0/19704: заголовок (поля/порядок), палитра — **0 расхождений**; эквивалентность «height offsets + размер» vs портовых «height+1 offsets» подтверждена (последний offset порта = поле `compressed_size`). **Transparent-индекс расходится:** оригинал берёт **наименьший** индекс палитры, равный `transparent_color`; если такого нет — **не пишет** поле (свежий объект → 0), а не `transparent_color & 0xFF`. Порт (`csx.cpp:36-42`) берёт `transparent_bgr & 0xFF` и **наибольший** дубликат. Corpus: `transparent_index` отличается в **257/19704** файлах (`transparent_color` отсутствует в палитре — 252; дубликат в палитре — 5), итоговый RGBA отличается в **203/19704** (у 252 «нет в палитре» порт метит индекс `0xFF`, оригинал — 0; пример: `engineres\gpanel\anim\bar_ap.csx`, `levels\pack\l10_1\bitmaps\static\static_0.csx`, `tc=0x00ff00ff` → `port_ti=255`, `orig_ti=0`). Unit `test_csx.cpp:90-103` пинит именно расходящееся правило. | **contradicted** | Backlog: прозрачность = first palette entry == `transparent_color`, иначе оставить 0 (подтвердить инициализацию `[this+0xc2]`); highest→lowest. Видимый эффект на minimap/static/panel/font. |
| P0-8 CSX RLE `0x69..0x6C` | RLE-декодер строки VA `0x1200587c` (RVA `0x587c`): `0x69` → 1 transparent (`[this+0xc2]`); `0x6A c n` → `c`×`n`; `0x6B v` → literal `v`; `0x6C n` → `n` transparent; иначе — literal байт. Декодирует ровно `width` пикселей (`eax = width`, пока не 0), переполнение строки → ошибка. Порядок/семантика операций **совпали**; независимый байт-парсер дал **0 расхождений RLE** на всех 19 447 не-спорных файлах (257 отличий — только значение transparent-индекса, см. P0-7). Тела строк: decode-loop VA `0x12006960` (`RVA 0x6960`). | **verified** | — |
| P0-9 CSX лимиты | Загрузчик оригинала не содержит проверок пикселей/размера/палитры: `width*height` идёт прямо в `imul`-аллокацию (`0x120069ae`), `color_count` — прямо в `alloc(cc*4)`. Порт вводит `kMaxPixels=64Mi`, `kMaxDimension=1e6`, `palette ≤256` (`csx.cpp:7-8,17-18,25-29`; D-015). Corpus: `max_color_count=256`, `max_pixels=58 380 000` (1400×41 700) — в пределах. | **partial** | Лимиты — robustness-политика порта, не поведение оригинала; на корпусе не срабатывают. |
| P0-10 SDB подпись/XOR `0xAA` | Corpus 315/315 `.sdb` (`sdb.cpp:7-26`): **290** с подписью `SDB ` (XOR не нужен), **25** без подписи → XOR `0xAA` **реально задействован**. Порт `Sdb::parse` — **315/315 OK**, всего `39 906` записей, **0** файлов с дубликатом `id`. `glpak decode-sdb` на unsigned-файлах даёт читаемый cp1251-текст: `sdb\items\tech_names.sdb` (1848 записей), `sdb\items\descriptions.sdb` (1848, русский), signed `sdb\hero.sdb` (28, русский). | **verified** | — (XOR-ветка доказана 25 реальными файлами; статический загрузчик SDB не трассирован — корпус достаточен). |
| P0-11 ITM условные блоки по типу | Загрузчик ITM: `GoldenLand.exe` VA `0x41e450` (RVA `0x1e450`); строка `items\data\%i.itm` @ VA `0x483820` (file `0x50820`, `.data1`); под структуру 0xA0, поля читаются последовательно. Corpus 1848/1848: независимый walker (таблица `itm.cpp:39-86`) расходует **ровно** `size` — `tail_nonzero=0`, `fail=0`; `unknown_type=0`. Все типы 0…28 присутствуют (напр. `7:183, 21:78, 22:78, 26:329, 28:6, 8:1, 9:3, 10:3`); `with_effects=583`, `with_shell=173`. Таблица блоков (damage 0–7/11–14/28, spell 6/21/22, charge 6, healing 19/20, recipe 26, damage_type 8–10, effects кроме 21) **согласована с корпусом** (иначе были бы tail≠0 или fail). | **verified** (corpus) | Статическая таблица типов в оригинале не декодирована до конца; корпус подтверждает. |
| P0-12 ITM неизвестный тип/хвост | Corpus: `unknown_type=0/1848`, `tail_nonzero=0/1848` — оба края **не задействованы** реальными данными. Оригинальный загрузчик найден (`0x41e450`), но fallthrough для типов >28 и политика хвостовых байт не трассированы. Порт: неизвестный тип проходит без блоков (`itm.cpp:26-27`), любой хвост — ошибка (`itm.cpp:87`); D-012 «пересмотреть». | **partial** | На реальных данных не проверяемо; статический разбор unknown/tail не завершён; нужен backlog, если поведение понадобится. |
| P0-13 BMP/PNG/JPG → RGBA | `image.cpp:13-48` (stb_image). Corpus: **`items.pak` 1938 BMP** и **все 2960 BMP** по 16 архивам декодируются, **0 отказов**, 605 различных размеров. Форматы BMP на корпусе: `BI_RGB` (`biCompression=0`) — **8 bpp paletted 2902**, **24 bpp 57**; RLE/16/32-bpp нет. Для таких файлов stb == GDI/DirectDraw. | **verified** (corpus) | Оригинал использует GDI/DirectDraw; для простых `BI_RGB` 8/24 bpp расхождений нет, но экзотические BMP (RLE) не покрыты. |

## 3. Детали P0-7 — расхождение прозрачности

`Client.dll` `0x12006cb4`:
```
idx = 0; loop i=[0..color_count): if palette[i]==transparent_color { [this+0xc2]=i; return 1 }
// не найдено: НЕ пишет [this+0xc2]; return 0 (поле остаётся прежним; свежий объект = 0)
```
Порт `csx.cpp:36-42`:
```
transparent_index = transparent_bgr & 0xFF;          // fallback
for i = color_count-1 downto 0:                       // наибольший дубликат
    if palette[i]==transparent_bgr { transparent_index=i; break; }
```
Следствия на корпусе (независимый парсер по дизассемблеру vs порт):

- **252** файла: `transparent_color` отсутствует в палитре (все с `tc=0x00ff00ff`
  — magenta colorkey). Порт ⇒ `transparent_index=255`; оригинал ⇒ `0`.
  У **203** из них итоговый RGBA отличается (меняются alpha/цвета), у 49 —
  визуально совпадает (нет спорных пикселей).
- **5** файлов: палитра содержит дубликат `transparent_color`; порт берёт
  наибольший индекс, оригинал — наименьший. RGBA при этом совпадает (оба
  индекса дают один и тот же BGR → прозрачный), различается только номер.
- Итого `transparent_index` различается в **257/19704**, RGBA — в **203/19704**.
- `dim/palette` — 0 расхождений; RLE — 0 расхождений (кроме значения
  transparent, см. выше).

Примеры (per-archive): `engineres\gpanel\anim\bar_ap.csx`,
`engineres\interface\console_fon.csx`,
`levels\pack\l10_1\bitmaps\minimap.csx`,
`levels\pack\l10_1\bitmaps\static\static_0.csx` — `tc=0x00ff00ff`,
`port_ti=255`, `orig_ti=0`.

## 4. Команды проверки (выполнено)

```powershell
$tools="I:\goldenland2dec\.local\toolchains";
$env:PATH="$tools\llvm-mingw-20261006-ucrt-x86_64\bin;$tools\ninja;$tools\cmake\cmake-4.4.4-windows-x86_64\bin;$env:PATH"
$env:GL_GAME_DIR="I:\Games\Златогорье-2"
# per-archive counts
foreach($a in @('engineres.pak',...,'wear.pak')){ build\bin\glpak.exe list $env:GL_GAME_DIR --archive $a }
# CSX statics (.csx xref / loader / RLE / transparent)
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x120061f4 --stop-address=0x12006a00 "$env:GL_GAME_DIR\Client.dll"
# ITM statics
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x41e450 --stop-address=0x41ea80 "$env:GL_GAME_DIR\GoldenLand.exe"
# SDB corpus decode (unsigned XOR proof)
build\bin\glpak.exe decode-sdb $env:GL_GAME_DIR --file 'sdb\items\tech_names.sdb'   --out "$env:TEMP\p0audit\tech.txt"   # 1848
build\bin\glpak.exe decode-sdb $env:GL_GAME_DIR --file 'sdb\items\descriptions.sdb'  --out "$env:TEMP\p0audit\desc.txt"   # 1848, русский
build\bin\glpak.exe decode-sdb $env:GL_GAME_DIR --file 'sdb\hero.sdb'                --out "$env:TEMP\p0audit\hero.txt"   # 28, русский
# temp sweep tool (вне репо, линк с libgl_assets.a)
clang++ --target=x86_64-w64-mingw32 -std=c++20 -O2 -I src\assets\include `
  "$env:TEMP\p0audit\tool.cpp" build\libgl_assets.a build\third_party\miniz\libminiz.a -o "$env:TEMP\p0audit\tool.exe"
& "$env:TEMP\p0audit\tool.exe" $env:GL_GAME_DIR
```

Вывод стенда (сокращённо):

```
CSX total=19705 empty=1 port_ok=19704 port_fail=0 orig_ok=19704 orig_fail=0
CSX mismatches: dim=0 palette=0 transidx=257 indices=257 rgba=203; trans_not_in_pal=252 dup_trans=5 colcount>256=0
CSX range: max_color_count=256 max_pixels=58380000 (1400x41700)
SDB total=315 empty=0 sig=290 nosig=25 xor_on=25 port_ok=315 port_fail=0 entries_total=39906 dupid_files=0
ITM total=1848 ok=1848 fail=0 tail_nonzero=0 unknown_type=0 with_effects=583 with_shell=173
BMP total=2960 ok=2960 fail=0 distinct_dims=605
```

BMP-форматы (merged, 2959 шт.): `bit=24 comp=0` → 57; `bit=8 comp=0` → 2902.

## 5. Files changed / commit / encoding

- Дописан этот раздел `P0-7…P0-13` в `docs/research/parity-audit-p0-p1-2026-12-13.md`.
- Обновлены строки P0-7…P0-13 в `docs/research/parity-matrix.md`.
- Production-код/тесты не менялись; временный стенд — вне репозитория
  (`%TEMP%\p0audit\`), не коммитится.
- Кодировка UTF-8 без BOM, `nul=0`; проверка — `nul=0`, `bom=False`.
- Commit: `docs: audit P0-7..P0-13 (CSX/SDB/ITM/images)` (hash — `git log -1`).

## 6. Open questions / concerns

- **P0-7 (главное):** порт метит индекс `transparent_bgr & 0xFF` (0xFF для
  magenta colorkey), оригинал — наименьший совпавший индекс или 0. Реально
  меняет RGBA у 203/19704 CSX (minimap, static_0, панель, шрифт). Нужен
  backlog-фикс. Остаточный вопрос: гарантирована ли инициализация
  `[this+0xc2]` в 0 конструктором объекта (в загрузчике — не пишется).
- **P0-11:** статическая таблица условных блоков в `GoldenLand.exe` не
  декодирована полностью; `verified` опирается на corpus 1848/1848 (tail=0) и
  найденный загрузчик `0x41e450`.
- **P0-12:** неизвестный тип (>28) и хвостовые байты отсутствуют в корпусе
  (0/1848); поведение оригинала для них не подтверждено.
- **P0-13:** проверены только `BI_RGB` 8/24 bpp; RLE/16/32-bpp BMP в корпусе
  нет, поэтому stb-vs-GDI по ним не сверялся.
- Статический загрузчик SDB не трассирован; XOR доказан 25 реальными файлами.
