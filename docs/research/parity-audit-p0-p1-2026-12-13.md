# Parity audit P0–P1 (assets/render) — re-verification

Дата: 2026-12-13. Спека: `docs/specs/2026-12-13-parity-audit-p0-p1-design.md`.
Задача 1 плана: PAK / VFS / cp1251 (P0-1…P0-6). Режим: read-only research,
production-код не менялся; данные игры не коммитятся (только counts/hash/пути).

Метод: статика `GoldenLand.exe` (`llvm-objdump`, `llvm-strings`,
`llvm-readobj`), полный data-sweep по 16 архивам (`glpak`), текущий код порта
(`pak.cpp`, `vfs.cpp`, `cp1251.cpp`) и unit-тесты. Регистр в evidence —
фактический; `RVA = VA − ImageBase` (`.text` у `GoldenLand.exe`:
`PointerToRawData == VirtualAddress == 0x1000`, поэтому file-offset = RVA).

> **Reproducibility note.** Counts marked «temp-harness-derived, not
> repo-reproducible» (P0-8 RLE 0/19447; P0-18 2450; P1-10 SEF 247/247 и
> packs 175/175; и т.п.) получены некоммиченными временными стендами
> (`%TEMP%\p0audit\tool.cpp`, `%TEMP%\opencode\p1audit\*`).
> **P0-7 (здесь 257/19704, RGBA 203) закрыт 2026-12-13 (D-139):** правило
> запинено `tests/assets/test_csx_real.cpp` (19704/252/5). Закоммитить
> sweep-тест для остальных чисел — задача `P1-10-repro` в `STATUS.md`.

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
| P0-2 payload `mode==0` raw / иначе zlib | Payload reader `GoldenLand.exe` RVA `0xdb2c`: read `mode` (`0xdbd3`), `test edx,edx; jne` (`0xdbe7`): `mode==0` → raw `ReadFile(size)` (`0xdbef`); `mode!=0` → `stored` u32 (`0xdc1f`) + inflate до `size` (`0xdc2c…`). Data: mode0=3850, mode1=30391, other=0; extract 33662/33662 без ошибок. Port `pak.cpp:230-247` (memory) / `258-278` (file). | **verified** | — |
| P0-3 дубликаты/лимиты | Оригинал не валидирует: duplicate name не отвергается (hash-insert/assign `0x40358c`, для равного приоритета остаётся первый), overlaps/`name_len`/`count`/`size` не проверяются (name читается в stack-буфер кадра `0xA8` при `+0x28`, т.е. практический предел ≈128 B). Port отвергает duplicates/overlaps и вводит лимиты (`pak.cpp:53-108`, `:134`, `:140-151`; `kMaxEntrySize=512 MiB`). Data: 0 дубликатов, 0 перекрытий, max name_len 87, count ≤ 10111, size ≤ 30 790 036 → строгость порта на корпусе не срабатывает. | **partial** | На malformed-архивах поведение расходится: оригинал молча перезаписывает/читает, порт возвращает `format`. Защитные лимиты — решение порта, не оригинал. |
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
| P0-7 CSX заголовок/палитра/transparent | Декодер в `Client.dll`: строка `.csx` @ VA `0x12123be4` (file `0x108be4`, `.data1`; RVA `0x123be4`). Загрузчик VA `0x120061f4` (RVA `0x61f4`): читает `u32 color_count` (`0x120062d9`), `u32 transparent_color` (`0x12006304`), палитру `color_count*4` (`0x1200636d`), `u32 width` (`0x12006433`), `u32 height` (`0x12006470`), `height` `u32` row-offsets (`0x12006548`), `u32 compressed_size` (`0x12006689`), затем RLE. Настройка прозрачности VA `0x12006cb4` (RVA `0x6cb4`). Corpus 0/19704: заголовок (поля/порядок), палитра — **0 расхождений**; эквивалентность «height offsets + размер» vs портовых «height+1 offsets» подтверждена (последний offset порта = поле `compressed_size`). **Transparent-индекс расходился (pre-fix):** оригинал берёт **наименьший** индекс палитры, равный `transparent_color`; если такого нет — **не пишет** поле (свежий объект → 0), а не `transparent_color & 0xFF`. Порт до фикса (`csx.cpp:36-42`) брал `transparent_bgr & 0xFF` и **наибольший** дубликат (исправлено 2026-12-13, D-139 — см. §3). Corpus: `transparent_index` отличается в **257/19704** файлах (`transparent_color` отсутствует в палитре — 252; дубликат в палитре — 5), итоговый RGBA отличается в **203/19704** (temp-harness-derived, not repo-reproducible) (у 252 «нет в палитре» порт метит индекс `0xFF`, оригинал — 0; пример: `engineres\gpanel\anim\bar_ap.csx`, `levels\pack\l10_1\bitmaps\static\static_0.csx`, `tc=0x00ff00ff` → `port_ti=255`, `orig_ti=0`). Unit `test_csx.cpp:90-103` пинил расходящееся правило (обновлён на 0/first). | **verified** (fixed 2026-12-13, D-139) | Закрыто 2026-12-13 (D-139): ascending first full-u32 match, 0 on miss; запинено `test_csx_real.cpp` (19704/252/5). Residual: original ctor zero-init `[this+0xc2]` unverified; порт явно ставит 0 (совпадает с 252). |
| P0-8 CSX RLE `0x69..0x6C` | RLE-декодер строки VA `0x1200587c` (RVA `0x587c`): `0x69` → 1 transparent (`[this+0xc2]`); `0x6A c n` → `c`×`n`; `0x6B v` → literal `v`; `0x6C n` → `n` transparent; иначе — literal байт. Декодирует ровно `width` пикселей (`eax = width`, пока не 0), переполнение строки → ошибка. Порядок/семантика операций **совпали**; независимый байт-парсер дал **0 расхождений RLE** на всех 19 447 не-спорных файлах (temp-harness-derived, not repo-reproducible) (257 отличий — только значение transparent-индекса, см. P0-7). Тела строк: decode-loop VA `0x12006960` (`RVA 0x6960`). | **verified** | — |
| P0-9 CSX лимиты | Загрузчик оригинала не содержит проверок пикселей/размера/палитры: `width*height` идёт прямо в `imul`-аллокацию (`0x120069ae`), `color_count` — прямо в `alloc(cc*4)`. Порт вводит `kMaxPixels=64Mi`, `kMaxDimension=1e6`, `palette ≤256` (`csx.cpp:7-8,17-18,25-29`; D-015). Corpus: `max_color_count=256`, `max_pixels=58 380 000` (1400×41 700) — в пределах. | **partial** | Лимиты — robustness-политика порта, не поведение оригинала; на корпусе не срабатывают. |
| P0-10 SDB подпись/XOR `0xAA` | Corpus 315/315 `.sdb` (`sdb.cpp:7-26`): **290** с подписью `SDB ` (XOR не нужен), **25** без подписи → XOR `0xAA` **реально задействован**. Порт `Sdb::parse` — **315/315 OK**, всего `39 906` записей, **0** файлов с дубликатом `id`. `glpak decode-sdb` на unsigned-файлах даёт читаемый cp1251-текст: `sdb\items\tech_names.sdb` (1848 записей), `sdb\items\descriptions.sdb` (1848, русский), signed `sdb\hero.sdb` (28, русский). | **verified (corpus)** | — (XOR-ветка доказана 25 реальными файлами; статический загрузчик SDB не трассирован — корпус достаточен). |
| P0-11 ITM условные блоки по типу | Загрузчик ITM: `GoldenLand.exe` VA `0x41e450` (RVA `0x1e450`); строка `items\data\%i.itm` @ VA `0x483820` (file `0x50820`, `.data1`); под структуру 0xA0, поля читаются последовательно. Corpus 1848/1848: независимый walker (таблица `itm.cpp:39-86`) расходует **ровно** `size` — `tail_nonzero=0`, `fail=0`; `unknown_type=0`. Все типы 0…28 присутствуют (напр. `7:183, 21:78, 22:78, 26:329, 28:6, 8:1, 9:3, 10:3`); `with_effects=583`, `with_shell=173`. Таблица блоков (damage 0–7/11–14/28, spell 6/21/22, charge 6, healing 19/20, recipe 26, damage_type 8–10, effects кроме 21) **согласована с корпусом** (иначе были бы tail≠0 или fail). | **verified** (corpus) | Статическая таблица типов в оригинале не декодирована до конца; корпус подтверждает. |
| P0-12 ITM неизвестный тип/хвост | Corpus: `unknown_type=0/1848`, `tail_nonzero=0/1848` — оба края **не задействованы** реальными данными. Оригинальный загрузчик найден (`0x41e450`), но fallthrough для типов >28 и политика хвостовых байт не трассированы. Порт: неизвестный тип проходит без блоков (`itm.cpp:26-27`), любой хвост — ошибка (`itm.cpp:87`); D-012 «пересмотреть». | **partial** | На реальных данных не проверяемо; статический разбор unknown/tail не завершён; нужен backlog, если поведение понадобится. |
| P0-13 BMP/PNG/JPG → RGBA | `image.cpp:13-48` (stb_image). Corpus: **`items.pak` 1938 BMP** и **все 2960 BMP** по 16 архивам декодируются, **0 отказов**, 605 различных размеров. Форматы BMP на корпусе: `BI_RGB` (`biCompression=0`) — **8 bpp paletted 2902**, **24 bpp 57**; RLE/16/32-bpp нет. Для таких файлов stb == GDI/DirectDraw. | **verified** (corpus) | Оригинал использует GDI/DirectDraw; для простых `BI_RGB` 8/24 bpp расхождений нет, но экзотические BMP (RLE) не покрыты. |

## 3. P0-7 — transparent index: pre-fix discrepancy, fixed (D-139)

> **Fixed 2026-12-13 (D-139):** `transparent_index` = ascending first full-u32
> palette match, `0` on miss; counts pinned by `tests/assets/test_csx_real.cpp`
> (`total=19704`, `absent=252`, `duplicates=5`). The pre-fix differential
> `257/203` is now structurally `0`. Residual: the original ctor zero-init of
> `[this+0xc2]` is unverified; the port sets `0` explicitly (matches the 252
> observed files). Description below is the pre-fix state.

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
- Итого `transparent_index` различается в **257/19704**, RGBA — в **203/19704**
  (temp-harness-derived, not repo-reproducible).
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

- **P0-7 (закрыто 2026-12-13, D-139):** порт до фикса метил индекс `transparent_bgr & 0xFF`
  (0xFF для magenta colorkey), оригинал — наименьший совпавший индекс или 0.
  Реально меняло RGBA у 203/19704 CSX (minimap, static_0, панель, шрифт).
  Фикс: ascending first full-u32 match, 0 on miss; запинено
  `tests/assets/test_csx_real.cpp` (19704/252/5). Остаточный вопрос:
  гарантирована ли инициализация `[this+0xc2]` в 0 конструктором объекта
  (в загрузчике — не пишется); порт явно ставит 0, что совпало с 252
  наблюдёнными файлами.
- **P0-11:** статическая таблица условных блоков в `GoldenLand.exe` не
  декодирована полностью; `verified` опирается на corpus 1848/1848 (tail=0) и
  найденный загрузчик `0x41e450`.
- **P0-12:** неизвестный тип (>28) и хвостовые байты отсутствуют в корпусе
  (0/1848); поведение оригинала для них не подтверждено.
- **P0-13:** проверены только `BI_RGB` 8/24 bpp; RLE/16/32-bpp BMP в корпусе
  нет, поэтому stb-vs-GDI по ним не сверялся.
- Статический загрузчик SDB не трассирован; XOR доказан 25 реальными файлами.

---

# Задача 3: LVL / LAO / SEF / PAD / frames / CS-save (P0-14…P0-20)

Дата: 2026-12-13. Режим: read-only research; production-код и тесты не менялись;
данные игры не коммитятся (только counts/пути). Метод: статика `GoldenLand.exe`
/ `Client.dll` / `Server.dll` (`llvm-objdump`, `llvm-strings`, `llvm-readobj`,
byte-search), полный corpus-sweep, текущий код порта и real/unit-тесты. Revision'ы
файлов — те же, что в Задаче 1 (`GoldenLand.exe` `7854019E…09FF`, `Client.dll`
`FBF213B4…5C16`, `Server.dll` `418E2560…C837`).

## 0. Counts (merged VFS, 16 архивов)

| Тип | Count |
|---|---:|
| `.lvl` | 175 |
| `.lao` | 33 (84 записи `(height,delay)`) |
| `.sef` | 261 |
| `.pad` | 276 (2450 анимаций) |
| `layer.jpg` | 175 |
| `anim_*.csx` | 84 |
| `.csx` | 19698 |

`glpak list` merged = 33662 строки; per-archive суммы совпадают с Задачей 2.

## 1. Real/unit tests (выполнено)

```powershell
$env:GL_GAME_DIR="I:\Games\Златогорье-2"
build\bin\gl_assets_real_tests.exe --test-case="*level*,*lao*,*sef*,*person*,*pad*,*frames*" --success
build\bin\gl_assets_tests.exe --test-case="*frames*" --success
```

```
[real] test cases: 13 | 13 passed | 0 failed | 48 skipped
[real] assertions: 8519 | 8519 passed | 0 failed
[unit] test cases:  5 |  5 passed | 0 failed | 288 skipped
[unit] assertions: 60 | 60 passed | 0 failed
```

stdout real-тестов: `real data parsed LVL: 175/175`; `real data parsed LAO: 33/33
across 33 packs`; `real data .sef: entries=261 parsed=261 failures=0`; `real data
.pad: entries=276 parsed=276 failures=0 animations=2450`.

## 2. P0-14 — LVL: 12 блоков / точный payload

Порт: `lvl.cpp:10-43` (`kBlockNames` 12, `read_block` строгий порядок + size),
`221-332` (payload-проверки и `trailing data after BLK_LFLS`). Real-тест
`test_real_levels.cpp:60-98` пинит `total == 175`, `parsed == total`, `chunks`
непусты; сами 12 блоков/payload проверяет `parse_lvl`.

Оригинал (`GoldenLand.exe`, ImageBase `0x00400000`): загрузчик уровня VA
`0x426807…0x4272cf`. Чтение блока — `0x401000`: читает 8 байт (2×u32) имени,
сравнивает с ожидаемым; при несовпадении читает `u32 size` и **пропускает**
`size` байт (`0x40104e…0x401063`), затем пробует следующий блок. То есть это
name-scan/skip, а не строгая последовательность. Строки (file offset → VA в
`.data1`): `BLK_LVER` `0x51c20→0x484c20`, `BLK_MPSZ` `0x484c2c`, `BLK_MHDR`
`0x484c50`, `BLK_MDSC` `0x484c5c`, `BLK_SDSC` `0x484c78`, `BLK_ADSC`
`0x484c84`, `BLK_TDSC` `0x484c90`, `BLK_CGRP` `0x484c9c`, `BLK_SENV`
`0x484ca8`, `BLK_DOOR` `0x484cb4`.

- **Версия.** `LVER` читается как `u32` (`0x4011ac`) и кладётся в `[obj+0x314]`
  (`0x426817…0x426831`). Ветвление: `cmp edx,0x10003` (`0x426b47`, `0x426ddc`,
  `0x427206`). `0x10003` = LE `03 00 01 00` = major 3, minor 1. Для версии 3.1
  SDSC/ADSC/TDSC/CGRP читаются в одном порядке; для иной версии — другой
  (лишнее поле, имя = константа `_NOT_DEFINED_` `0x484c68`). Corpus: **175/175
  LVL — version 3.1**. Порт version не ветвит и всегда использует 3.1-layout;
  на retail это 0 расхождений, но non-3.1 не моделируется. Unit
  `test_lvl.cpp:218-219` использует 3.7 — это не oracle оригинала.
- **DOOR.** Оригинал: count `u32`, затем **6** строк на запись
  (`0x427318…0x4275a7`), запись 0x18C байт. Порт `parse_doors`
  (`lvl.cpp:195-218`) читает 6 строк и берёт `fields[0]`/`fields[3]`. Corpus:
  226 дверей. Совпадает.
- **SENV.** Оригинал: `BLK_SENV` передаётся в vtable-объект (`0x4272aa…
  0x4272cd`); поля разбирает отдельный обработчик. Порт `parse_environment`
  (`lvl.cpp:147-193`) и real-тест `audio real: level environment from BLK_SENV`
  проходят; 25 уровней с пустым SENV. Layout порта на корпусе не падает
  (0/175), но внутренний парсер оригинала в этом срезе не декодирован.
- **WTHR/LFLS.** Строк `BLK_WTHR`/`BLK_LFLS` **нет ни в одном** из трёх
  бинарников (ASCII byte-search по всему файлу). Реальный `.lvl` содержит все
  12 блоков в порядке `LVER,MPSZ,MHDR,MDSC,SDSC,ADSC,TDSC,CGRP,SENV,WTHR,DOOR,LFLS`
  (проверено на `l1_1`). Порт валидирует `WTHR size==4` и `LFLS u32`
  (`lvl.cpp:310-326`); в бинарниках нет name-строк `WTHR`/`LFLS` — оригинал
  использует generic name-scan/skip, это расширение порта/редактора.

**Статус: verified (corpus 3.1).** Расхождения (на данных 0/175): строгий
12-блочный порядок и WTHR/LFLS-валидация отличаются от name-scan/skip
оригинала; non-3.1-ветка не моделируется.

## 3. P0-15 — walk-grid / проходимость

Порт: `walk_grid.cpp:16-39` (слово `relief | sound<<16`, биты `0x100<<sub`,
`sub=(x&1)+2*(y&1)`, чанк 2×2 тайла). Live-факт: `world+0x330`, геттер
`FUN_00426234`, vtable `0x484a00`, `l1_1` 230×224 = **51520** клеток, 18028
blocked, **0/51520** расхождений (`p4b2-walkability-pathfinding.md:73-96`;
`parity-audit-p4.md` C1–C4; real `test_walk_grid.cpp:106-118`).

Чанки хранятся в файловом порядке (`lvl.cpp:261-271`, индекс
`cx*chunk_height+cy`); column-major строится в `build_walk_grid` — это портовая
деталь, подтверждённая live-сверкой 0/51520, а не отдельный формат LVL.

**Статус: verified.**

## 4. P0-16 — LAO `(height,delay)`

Порт: `lao.cpp:11-31` — последовательность LE-пар `(u32 height, u32 delay)`,
size%8. Real: 33/33 файла, 33 pack'а (`test_real_levels.cpp:100-138`).

Оригинал (`Client.dll`, ImageBase `0x12000000`): LAO-путь
`levels\pack\%s\data\animated\%s.lao` @ file `0x109bfc` (VA `0x12124bfc`),
anim-путь `anim_%d` @ `0x12124c20`. Загрузчик VA `0x1202ae76`: два `ReadFile`
по 4 байта → height (`[ebp-0x844]`), delay (`[ebp-0x840]`), затем ctor
`0x120215b4` получает height/delay. Ctor: `frame_count = image_height / height`
(`idiv` `0x120215f7`), `>0x80` → ошибка (`0x12021601`); `delay` пишется в
`[obj+0x20]/[obj+0x24]`, при `delay<=0` ставится `1`
(`0x12021721`/`0x1202182a`). Кадры: y = 0, height, 2·height, … (`0x1202164f`).

Corpus: 84 записи, height 22..1488, delay **50..100**, 0 нулевых/отрицательных.
Единица `delay` в бинарнике явно не названа (ms — по `animation_frame_index`
порта, который делит `elapsed_ms`); в data `delay==0` не встречается (0/84).

**Статус: verified (parse).** Fixed 2026-12-13, closed 2026-12-14 (D-141): `animation_frame_index`
трактует `delay_ms==0` как 1 ms (`Client` `0x12021721`/`0x1202182a`); unit
`test_animation.cpp` (`(0,0,4)==0`, `(1,0,4)==1`, `(4,0,4)==0`, `(501,0,4)==1`).
Retail 0/84 нулевых delay → данных не меняет. Pre-fix: порт рисовал кадр 0
(`render/animation.cpp:7`), оригинал ставит 1. Unit `delay` (ms) не назван в
бинарнике напрямую, но выводится из `animation_frame_index`.

## 5. P0-17 — SEF: pack/persons/cell_groups

Порт: `sef.cpp` (самописный `Lexer`, секции `pack`, `persons`,
`points_entrance`, `cell_groups`, `triggers`, `doors`; неизвестные ключи
игнорируются, `{...}` — `skip_balanced`). Real: 261/261 `.sef`
(`test_real_persons.cpp:195-232`), `l1_1` — 16 persons, 9 cell groups,
15 person-скриптов (`:89-193`).

Оригинал (`Server.dll`, ImageBase `0x14000000`): SEF-загрузчик VA
`0x14031409…0x140315a4`. Секции сравниваются со строками `pack:`
(`0x1408fefc`), `persons:` (`0x1408ff3c`), `points_entrance:` (`0x1408ff28`),
`cell_groups:` (`0x1408ff18`), `triggers:` (`0x1408ff0c`), `doors:`
(`0x1408ff04`); при несовпадении — переход к следующему токену
(`0x14031549→0x140315a4`), т.е. неизвестная секция пропускается. Person-поля:
`direction`, `radius`, `route`, `route_type`, `tribe`, `scr_dialog`, `scr_inv`
(`0x82b94…0x82be4`) — порт использует ровно эти имена.

**Статус: verified (corpus+keys).** Точный лексер/грамматика (кавычки,
комментарии, вложенные `{}`) — портовая реализация; побайтовой сверки
токенайзера нет.

## 6. P0-18 — PAD: header/masks/crops/shadow/trailer

Порт: `pad.cpp:196-279` (`PAD `, `dataSize`, `masks`, 12-байтный header;
per-anim `size,delay,framesPerRow,frameWidth,frameHeight,anchorX/Y,
movementX/Y float`, crops-table, shadow-frame, shadow-crops; trailer
`u32 count + count*(i32,i32)` и повторные анимации, `read_trailing`
`pad.cpp:162-193`).

Corpus sweep (temp-стенд по `libgl_assets`, вне репо): **276 файлов, 2450
анимаций, 0 fail**, 0 `delay<=0`, 191495 crop-прямоугольников, 315640
shadow-crop, `max framesPerRow = 33`; типы `0x1:181,0x2:179,0x4:276,0x8:264,
0x10:276,0x20:179,0x40:86,0x80:267,0x100:273,0x400:181,0x10000:169,
0x20000:55,0x40000:25,0x80000:39`.

Формат — из редактора `DarkContact/GoldenLandEditor` (`PAD_Parser.cpp`,
`formats.md:169-217`), а не из `Client.dll`; спец-файл
`persons/l0.p1081_interwizards07/*.pad` содержит trailer-анимации и проходит.

**Статус: partial.** Тест `test_real_persons.cpp:46-87` пинит только
`animations > 0` (2450 видно в stdout, но не assert); оригинальный
`Client.dll`-парсер PAD в этом срезе не декодирован; crops/shadow рендером не
потребляются (P4a-6).

## 7. P0-19 — CSX frames по LAO

Порт: `csx_frames.cpp:12-44` — `frame_count = ceil(image_height/frame_height)`,
последний кадр обрезается до остатка. Unit `test_csx_frames.cpp` 5/5
(60 assertions), включая «last frame may be shorter».

Оригинал (`Client.dll` ctor `0x120215b4`): `frame_count = floor(image_height /
height)` (`idiv` `0x120215f7`), `>0x80` → ошибка; кадры y = 0, height,
2·height, … — **остаток отбрасывается**, короткого последнего кадра нет.

Corpus: 84 total `anim_*.csx` / 83 in-range by LAO index / 82 referenced by
non-empty ADSC; 28 уровней с `BLK_ADSC`; 85 описаний; 82/82
используемых `anim_<i>.csx` декодируются и нарезаются по `lao[i].height` без
ошибок; у всех `image_height % height == 0` (0 коротких кадров). Расхождения
описаний и LAO: `l3_2` (3/2), `l4_1` (2/1), `l4_2` (2/1) — это P1-3
(ADSC↔anim/lao mapping), не frame-slice. Не используются 2 файла:
`l9_2/anim_0.csx` (ADSC count==0) и `l89_1_a/anim_4.csx` (LAO 4 записи,
`number=4`).

**Статус: verified.** Fixed 2026-12-13, closed 2026-12-14 (D-141): `slice_csx_frames` режет по
floor `height/frame_height`, полные кадры, остаток отбрасывается, короткого
последнего кадра нет; unit `test_csx_frames.cpp` (2×6/4→1 кадр; 2×5/2→2 кадра).
Retail 0/83 неделимых высот → данных не меняет; `l89_1_a` `anim_4`
41700/834=50 кадров без изменений. Pre-fix: порт использовал ceil и короткий
последний кадр. Real-data sweep в тестах отсутствует (только синтетический
unit); mapping — P1-3. Residual: `frame_height > image.height` остаётся
порт-защитой (оригинал клампит).

## 8. P0-20 — CS / person_script / save (cross-reference)

Только cross-reference: evidence принадлежит P3a/P4a/P2-15. CS — `cs.cpp`,
`parity-matrix` P3-1…P3-3 (555/555, 338977 nodes, partial); person-скрипты —
`person_script.cpp`, P4a-8 (15/15 `l1_1`); save — `save.cpp`, P2-12/P2-15
(header anonymous/28, payload decode/load, writer). В этом срезе не
аудировалось.

**Статус: partial (cross-ref).**

## 9. Files changed / commit / encoding

- Дописан раздел `P0-14…P0-20` в `docs/research/parity-audit-p0-p1-2026-12-13.md`.
- Обновлены строки P0-14…P0-20 в `docs/research/parity-matrix.md`.
- Production-код/тесты не менялись; временные стенды — вне репозитория
  (`%TEMP%\p3audit\`), не коммитятся.
- Кодировка UTF-8 без BOM, `nul=0`; проверка — `nul=0`, `bom=False`.
- Commit: `docs: audit P0-14..P0-20 (LVL/LAO/SEF/PAD/frames/CS)`.

## 10. Open questions / concerns

- **P0-14:** оригинал не читает `BLK_WTHR`/`BLK_LFLS` (строк нет); порт требует
  12 блоков и валидирует их. Files с иным набором/порядком блоков порт отвергнет,
  оригинал — нет. Non-3.1 LVER-ветка оригинала (`_NOT_DEFINED_`) не
  моделируется; retail 175/175 — 3.1.
- **P0-16 (fixed 2026-12-13, closed 2026-12-14, D-141):** `delay_ms==0 → 1` реализован в
  `animation_frame_index`; unit `test_animation.cpp`; retail `delay==0` 0/84.
  Unit `delay` (ms) выводится из `animation_frame_index`, прямо в бинарнике не
  назван.
- **P0-18:** тест не пинит 2450; формат из редактора, не из `Client.dll`.
- **P0-19 (fixed 2026-12-13, closed 2026-12-14, D-141):** floor-нарезка, остаток отброшен, короткого
  кадра нет; unit `test_csx_frames.cpp`; retail 0/83 неделимых высот;
  `l89_1_a` `anim_4` (41700/834=50) без изменений. Residual: `frame_height >
  image.height` — порт-защита. ADSC↔anim/lao mismatch — P1-3.
- **P0-17:** лексер/грамматика — портовая; key-set и skip неизвестных секций
  подтверждены `Server.dll`.

---

# Задача 4: P1 loader / statics / animations (P1-1…P1-5)

Дата: 2026-12-13. Режим: read-only research; production-код и тесты не менялись;
данные игры не коммитятся (только counts/имена/пути). Метод: статика `Client.dll`
(`llvm-objdump`, `llvm-strings`, `llvm-readobj`, byte-search) + `GoldenLand.exe`
для пути LVL, разбор реальных `.lvl`/`.lao` (собственный байт-парсер ADSC/LAO),
текущий код порта (`level_loader.cpp`, `level_screen.cpp`, `animation.cpp`) и
real-тест `test_level_loader.cpp`. Revision `Client.dll`
`FBF213B4B820E767A529556D0F7E4D29EE2202E7E39C3E49043F49D55DAB5C16`
(ImageBase `0x12000000`), `GoldenLand.exe` `7854019E…09FF` (ImageBase
`0x00400000`).

## 0. Ключевой результат

**P1-3 разрешён: оригинал связывает ADSC-описание с анимацией по полю
`number`, а не по индексу после сортировки.** Рендер анимаций
(`FUN_1202d984`) индексирует массив анимаций через `[desc+0x114]` (это `number`:
`imul ecx,[eax+0x114],0x858; add ecx,[edx+0x11c]`), а загрузчик читает
`anim_<i>.csx`+`lao[i]` для `i = 0..max(number)`; эффективно — **`anim_<number>.csx`
нарезается по `lao[<number>]` и рисуется в `(desc.x, desc.y)`, по одной копии на
каждое ADSC-описание**. Порт (`level_loader.cpp:224-268`) сортирует описания по
`number` и грузит `anim_<sorted_index>`+`lao[i]` с `min(count, lao)` — это
**противоречит** оригиналу на `l3_2/l4_1/l4_2/l89_1_a` (см. §3). Аналогично для
статики: оригинал тоже выбирает `static_<number>` (по `number`), поэтому P1-2
совпадает с портом.

> **Fixed 2026-12-13 (D-140):** `level_loader.cpp` maps each ADSC description to
> `anim_<number>.csx` + `lao[number]` in file order; duplicate numbers draw the
> same file at each position; out-of-range `number` uses `lao.back()` (stale,
> inferred). Tests: `l1_1/l3_2/l4_1/l4_2/l89_1_a`. The `contradicted` analysis
> below (§3) is the pre-fix state, kept for the record; P1-3 is now `verified`.

## 1. Дизасм загрузчика: `Client.dll` VA `0x1202aa00…0x1202b240`

Одна функция строит из контейнера уровня массивы масок/alt-масок/статики/анимаций.
Коллекции берутся из объекта `[0x12110f3c]` (vtable):

- **маски**: `+0x38` count / `+0x20` element, `number` в `+0xc`;
- **статика (SDSC)**: `+0x40` count / `+0x24` element, `number` в `+0x114`;
- **анимации (ADSC)**: `+0x3c` count / `+0x28` element, `number` в `+0x114`.

Для массива считается `N = max(number) + 1` (цикл `0x1202aa22`, `0x1202aa95`,
`0x1202af85`), затем выделяется `N` элементов: статика/маски stride **200**
(`0x1202aae4…`, `0x1202afe2…`), анимации stride **`0x858`** (`0x1202adbb`).
Имена файлов строятся `sprintf` с двумя аргументами `(format, pack, index)`:

| Формат | VA (file) | push index | xref |
|---|---|---|---|
| `levels\pack\%s\bitmaps\masks\mask_%d` | `0x12124b70` (`0x109b70`) | `ebx` (`0x1202ab75`) | `0x1202ab7d` |
| `levels\pack\%s\bitmaps\masks\alt\mask_%d` | `0x12124bb4` | `ebx` | `0x1202acf1` |
| `levels\pack\%s\data\animated\%s.lao` | `0x12124bfc` | — (`pack`×2) | `0x1202ae47` |
| `levels\pack\%s\bitmaps\animated\anim_%d` | `0x12124c20` | `ebx` (`0x1202aeb6`) | `0x1202aebe` |
| `levels\pack\%s\bitmaps\static\static_%d` | `0x12124c5c` | `ebx` (`0x1202b070`) | `0x1202b078` |
| `levels\pack\%s\bitmaps\layer.jpg` | `0x12124c84` | — | `0x1202b3db` |
| `levels\pack\%s\bitmaps\layer.bmp` | `0x12124ca8` | — (fallback) | `0x1202b41f` |

Важно: `%d` = **счётчик цикла `ebx`** (0…N−1), а не `number[i]`; `N = max(number)+1`.
Для анимаций LAO читается последовательно (`ReadFile` 4+4 Б на каждой итерации
`0x1202ae76`, height в `[ebp-0x844]`, delay в `[ebp-0x840]`) и передаётся в ctor
`0x120215b4` (`this=&anims[i]`). Alt-маска грузится только если у описания
установлен бит `[desc+0x8] & 1` (`0x1202acb5`). `layer.jpg` — первичный,
`layer.bmp` — фолбэк при неудаче (`jne 0x1202b48e`).

## 2. Дизасм рендера: `0x1202d53c` (статика), `0x1202d984` (анимации)

**Статика `FUN_1202d53c`** (D-036 RVA `0x2d53c` подтверждён): итерирует описания
через `vtable+0x40`/`+0x24`, для каждого `eax`:

```
[0x1202d57f] mov edx,[eax+0x114]        ; number
[0x1202d616] lea esi,[edx+edx] ...       ; number*200
[0x1202d638] add ecx,[edi+0x118]         ; &statics[number]
[0x1202d64c] add edi,[eax+0x10c]         ; x
[0x1202d62e] add esi,[eax+0x110]         ; y
```

То есть рисуется `statics[number]` (файл `static_<number>.csx`) в `(x,y)`.

**Анимации `FUN_1202d984`** (D-036 RVA `0x2d984` подтверждён): итерирует описания
через `vtable+0x3c`/`+0x28`, для каждого `eax`:

```
[0x1202da47] imul ecx,[eax+0x114],0x858  ; number*0x858
[0x1202da57] add ecx,[edx+0x11c]         ; &anims[number]
[0x1202da5f] mov edx,[eax+0x10c]         ; x
[0x1202da65] mov eax,[eax+0x110]         ; y
[0x1202da8b] call 0x12021524             ; draw(anims[number], x, y)
```

Позиция `(desc.x, desc.y)` используется напрямую — вычитания половины размера нет
→ **anchor = левый верхний угол** (статика и анимации). Значит эффективное правило
оригинала: **файл = `anim_<number>.csx`, кадр/размер = `lao[number]`, позиция =
описание с этим `number`; несколько описаний с одним `number` → один и тот же файл
рисуется несколько раз.**

## 3. P1-3 — pre-fix `contradicted` analysis (fixed 2026-12-13, D-140)

`l1_1` (единственный уровень, который пинит тест): ADSC `numbers=[0,1]`, LAO=2,
`anim_0/anim_1` → sorted-index == number, совпадение **случайное**.
`test_level_loader.cpp:42-74` проверяет именно `l1_1`.

Реальные проблемные уровни (ADSC из LVL, LAO из `<pack>.lao`, файлы из VFS):

| Level | ADSC `(number,name,x,y)` в файловом порядке | файлы | LAO | Оригинал (`number`) | Порт (sort+index, `min(count,lao)`) |
|---|---|---|---|---|---|
| `l3_2` | `1 (432,783)`, `0 (2087,230)`, `0 (579,-272)` | `anim_0,anim_1` | 2 | `anim_1@(432,783)`, `anim_0@(2087,230)`, `anim_0@(579,-272)` | `anim_0@(2087,230)`, `anim_1@(579,-272)` — потерян `(432,783)`, подмена в `(579,-272)` |
| `l4_1` | `0 L4_1_ANIM_0 (57,305)`, `0 L4_1_ANIM_0_1 (1932,691)` | `anim_0` | 1 | `anim_0` в обеих точках | одна копия `@(57,305)` — вторая потеряна |
| `l4_2` | `0 (2159,1789)`, `0 (2523,1577)` | `anim_0` | 1 | `anim_0` в обеих точках | одна копия `@(2159,1789)` |
| `l89_1_a` | `1 …anim_1 (688,1106)`, `2 …anim_2 (982,2148)`, `4 …anim_4 (2200,1866)`, `0 …anim_0 (1388,2395)` | `anim_0..anim_4` | 4 | `anim_1,anim_2,anim_4,anim_0` (max=4→N=5) | `anim_0,anim_1,anim_2,anim_3` — для `number=4` взят `anim_3`, `anim_4` не рисуется |

`name`-поля (`L89_1_A_anim_4`, `L4_1_ANIM_0_1`) подтверждают `number → файл`.
Примечание `l89_1_a`: `N=max+1=5`, но LAO содержит 4 записи → 5-й `ReadFile`
(height/delay для `anim_4`) читается за EOF и оставляет прежние значения
`[ebp-0x844]/[ebp-0x840]` (т.е. от `lao[3]`); точное stale-поведение не пинится,
но выбор `anim_4` для `number=4` доказан.

**Verdict P1-3 = `contradicted` (pre-fix; fixed 2026-12-13, D-140 → `verified`).**
Точное правило оригинала (реализовано в порте):
1. для каждого ADSC-описания `d`: файл `bitmaps/animated/anim_<d.number>.csx`,
   нарезка/тайминг по `lao[d.number]` (height/delay), позиция `(d.x, d.y)`;
2. одна копия на каждое описание; дубли `number` → один файл в разных позициях;
3. грузить `anim_0..anim_(max(number))` и `lao` по индексу (=номеру); **не**
   сортировать и **не** ограничивать `min(ADSC_count, LAO_count)`.

## 4. P1-1 — SEF → pack → LVL → `layer.jpg`

- LVL-путь `levels\lvl\%s.lvl` — `GoldenLand.exe` file `0x51b94`; pack берётся из
  SEF (`pack:`) → `levels\lvl\<pack>.lvl`.
- Фон — `levels\pack\%s\bitmaps\layer.jpg` `0x12124c84` (`0x1202b3d5`), фолбэк
  `layer.bmp` `0x12124ca8` (`0x1202b419`).
- Порт (`level_loader.cpp:34-56,75-142`) повторяет цепочку точно, но **не**
  пробует `layer.bmp`. На retail 175/175 pack имеют `layer.jpg` → влияния 0.
- Несовпадение фона и `BLK_MPSZ` — только `warning` (оригинал просто грузит).
**Статус: verified (цепочка).** Пробел: `layer.bmp`-фолбэк не реализован (minor).

## 5. P1-2 — статика

- Оригинал: `static_<number>.csx` (по `number`), anchor = левый верхний угол,
  порядок отрисовки = порядок описаний в контейнере (`vtable+0x40`).
- Порт (`level_loader.cpp:176-203`) грузит `static_<description.number>` — по
  `number`, **совпадает**; anchor top-left (порт рисует по `object.x/y`).
- Порядок: порт сортирует по `number`, оригинал — container order; для P1-baseline
  это расхождение, но финальная композиция — Y-sort (A7/D-036) → порядок
  **superseded**. Дубли `number` порт грузит повторно (как оригинал).
- Гэпы/битые `static_<number>`: оригинал оставляет пустой слот, порт — `warning+skip`
  (error-policy, P1-9).
**Статус: verified (mapping/anchor)** с оговоркой про порядок (superseded).

## 6. P1-4 — тайминг анимаций

- Формула (кадр): `FUN_12021b60`, `frame_index = ((t - start) / delay) % frame_count`,
  целочисленно (`div ecx` `0x12021bc0`/`0x12021be5`/`0x12021c04`, `idiv ecx`
  `0x12021cc6`/`0x12021cda`).
- Таймер `[0x120f51b0]` — delay-import слот; его значение указывает на ASCII
  `GetTickCount` (file `0xf6632`) → **единица `delay` = миллисекунды** (единственные
  импорты времени — `GetTickCount`/`timeGetTime`, оба ms).
- `start` = `[obj+0x838]`, записывается в `0x12021554` → `0x12021cf0(now)` при
  загрузке уровня; зацикливание: `0x12021d10(arg=0)` ставит `[+0x83c]=0`,
  `[+0x844]=1` → простой `% frame_count` (цикл).
- `delay <= 0 → 1` в ctor `0x1202161d`/`0x12021721` (совпадает с P0-16).
- Порт `animation.cpp:5-10` — та же формула; `delay==0 → 1` (fixed D-141,
  совпадает с P0-16); retail `delay==0` 0/84. `elapsed` origin: порт —
  `simulation_clock_ms_` от старта приложения (не сбрасывается на загрузке
  уровня), оригинал — время загрузки уровня (постоянный сдвиг фазы, цикл тот же).
**Статус: partial.** Формула, unit (ms) и `delay==0 → 1` — подтверждены (D-141);
остаётся origin `elapsed` (сдвиг фазы; на данных не влияет).

## 7. P1-5 — порядок отрисовки

Заменён A7 (D-036, Y-sort статика/LAO/персоны: `FUN_120c8e68`, comparator
`FUN_1202bbdc`) и A8 (D-037, маски). Baseline `фон → статика → анимации` из P1
**superseded**. Остаточное: порт-`render` (`level_screen.cpp:574-590`) рисует
статику → анимации → Y-sort только персон, т.е. единый Y-sort всех объектов
(D-036) ещё не реализован; это территория A7/D-036, не P1.
**Статус: superseded (A7/A8).**

## 8. Команды проверки (выполнено)

```powershell
$tools="I:\goldenland2dec\.local\toolchains"
$env:PATH="$tools\llvm-mingw-20261006-ucrt-x86_64\bin;$env:PATH"
$gd="I:\Games\Златогорье-2"
$od="$tools\llvm-mingw-20261006-ucrt-x86_64\bin\llvm-objdump.exe"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x1202aa00 --stop-address=0x1202b500 "$gd\Client.dll"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x1202d53c --stop-address=0x1202d700 "$gd\Client.dll"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x1202d984 --stop-address=0x1202db60 "$gd\Client.dll"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x12021524 --stop-address=0x12021e20 "$gd\Client.dll"
# ADSC/LAO парсинг реальных файлов (l1_1,l3_2,l4_1,l4_2,l89_1_a) + glpak list
```

## 9. Files changed / commit / encoding

- Дописан раздел `P1-1…P1-5` в `docs/research/parity-audit-p0-p1-2026-12-13.md`.
- Обновлены строки P1-1…P1-5 в `docs/research/parity-matrix.md`.
- Production-код/тесты не менялись; данные не коммитились.
- Кодировка UTF-8 без BOM, `nul=0`.
- Commit: `docs: audit P1-1..P1-5 (loader/statics/animations)`.

## 10. Open questions / concerns

- **P1-3 (главное):** порт грузит по sorted-index — ломает `l3_2/l4_1/l4_2/l89_1_a`
  (потеря/подмена/несколько копий). Нужен backlog-фикс по правилу §3 и all-level
  real-тест; текущий `test_level_loader.cpp` проверяет только `l1_1` (numbers
  `[0,1]`), поэтому дефект не ловит.
- **P1-4:** `delay==0` (порт кадр 0 / оригинал 1) и origin `elapsed` (host vs
  время загрузки) — на retail 0/84, но при `delay<=0`/длинной сессии фаза разойдётся.
- **P1-1:** нет `layer.bmp`-фолбэка (retail 175/175 jpg → 0).
- **l89_1_a:** `N=max(number)+1=5 > LAO(4)` → оригинал читает 5-ю LAO за EOF;
  точное значение для `anim_4` (stale) не пинится (выбор `anim_4` доказан).

---

# Задача 5: P1-6…P1-12 (grid/camera/renderer/errors/real-data/screenshot/masks)

Дата: 2026-12-13. Режим: read-only research; production-код и тесты не менялись;
данные игры не коммитятся. Метод: статика `Client.dll` / `Server.dll` /
`GoldenLand.exe` (`llvm-objdump`, `llvm-strings`, `llvm-readobj --coff-imports`,
байт-поиск), текущий код порта (`level_screen.cpp`, `camera.cpp`, `texture.cpp`,
`sdl_context.cpp`, `level_loader.cpp`, `mask_selection.cpp`, `trigger_runtime.cpp`)
и реальный прогон. Ревизии — те же, что в Задаче 1: `Client.dll`
`FBF213B4…5C16` (ImageBase `0x12000000`), `Server.dll` `418E2560…C837`
(`0x14000000`), `GoldenLand.exe` `7854019E…09FF` (`0x00400000`).

## P1-6…P1-12 — таблица

| ID | Evidence (RVA / data / test) | Статус | Пробел |
|---|---|---|---|
| P1-6 тайлы 12×9 / чанк 24×18 | Тайл→мир: `Server.dll` `FUN_140222d0` RVA `0x222d0`: `lea edi,[eax+eax]; add edi,edi; add edi,edi; lea edi,[edi+4*eax+0x6]` = `x*12+6`; `lea ecx,[edx+8*edx+0x4]` = `y*9+4` → тайл **12×9**. Чанк = 2×2 тайла; `BLK_MHDR` `size = 8 + chunkW*chunkH*24` (4 тайла × 6 B) → чанк **24×18**. Live mask-grid `renderer+0x8344` = **115×112** клеток по **24×18 px** (`ReadProcessMemory`, `a8-mask-parity.md:76-80`); `FUN_1202BF60`: `cell_x=px/24`, `cell_y=py/18` (`a8-mask-parity.md:131-132`). Порт: `level_screen.cpp:34-35` (`kTileWidth=12`,`kTileHeight=9` для walk-overlay `:1087-1099`), `:837-876` (mask-клетки 24×18), `camera.cpp:9-10` (`kCellW=24`,`kCellH=18`). | **verified** | Статика/фон **не** используют сетку: статика — пиксельные `(x,y)` из `BLK_SDSC` (P1-2, `FUN_1202d53c`), фон — `layer.jpg` 1:1 (P1-1). Т.е. «12×9 для статики/фона» неприменимо (N/A), а не пробел; сетка подтверждена независимо (`Server.dll` + live) — не только Person. |
| P1-7 камера clamp/pan/zoom | Порт: `camera.cpp:30-83` — clamp `[0, world−view]`, центрирование если мир меньше экрана; pan `600/zoom` px/с; zoom `0.25…4.0`, шаг `1.1` к курсору; `tools/glview/main.cpp:402-488` (WASD/drag/wheel), `:535-539` (`--camera-x/--camera-y`). Это **viewer**-камера (свободная панорама/зум). Оригинал — игровая камера следует за героем (3rd-person iso; PROJECT `P10` «Камера и параллакс»); в этом срезе статически/live не извлечена. | **unverified vs original** | Точное различие: порт хранит абсолютный top-left `camera.x/y` + пользовательский zoom/pan; оригинал центрирует камеру на герое без пользовательской панорамы/зума в геймплее. Не claim parity; backlog **P10**. |
| P1-8 текстуры nearest/RGBA32/blend | Порт: `sdl_context.cpp:24` `SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY,"0")` = nearest; `texture.cpp:57-66` `SDL_PIXELFORMAT_RGBA32` + `SDL_BLENDMODE_BLEND`; CSX alpha **0/255** (`csx.cpp:85-99`: transparent index → `{0,0,0,0}`, иначе alpha 255). Оригинал: `Client.dll` импортирует только `DDRAW.dll` (`DirectDrawCreateEx`) + `GDI32.dll` (`TextOutA`/`SetTextColor`/`SetPixel`/`LineTo`/`CreateFontA`/`SetMapMode`/…); `GoldenLand.exe`/`Server.dll` — без ddraw/gdi32/d3d; **D3D нет**. Т.е. путь = DirectDraw-Blt + GDI-текст/вектор. | **partial** | DirectDraw Blt флаги (nearest/colorkey) и GDI-текст статически не изолированы. Для CSX alpha 0/255 `BLEND` эквивалентен colorkey; фон `layer.jpg` — RGB. Backlog: подтвердить Blt-фильтрацию/colorkey и замену GDI-текста (P3-15 TTF). |
| P1-9 ошибки fatal vs warning+skip | `level_loader.cpp`: **fatal** — SEF read/parse (`:75-81`), пустой pack (`:84-85`), LVL read/parse (`:87-93`), background read/decode (`:131-140`), persons (`:271-274`). **warning+skip** — door без LVL cell group (`:98-108`), mask read/decode (`:152-174`), static read/decode (`:176-203`), LAO read/parse (`:205-222`), anim read/decode/slice (`:224-268`), ADSC↔LAO count mismatch (`:231-235`), MPSZ↔background mismatch (`:144-150`). Реальный прогон 247 SEF: **40** skip-mask-missing (все 40 — sentinel `mask_4294967295`/`0xFFFFFFFF`, т.е. `BLK_MDSC.number == -1`), **3** anim-count-mismatch (`l3_2` 3/2, `l4_1` 2/1, `l4_2` 2/1), **1** person-no-route; 0 MPSZ/bg, 0 door, 0 static. | **partial** | Не тестированы/отсутствуют в корпусе: missing LAO, битый static CSX, MPSZ≠background, door без cell-group — нет fault-injection тестов; ADSC/LAO mismatch задействован (3 уровня), но unit-тестом не пинится. Поведение оригинала на этих ошибках не конвертировано. Backlog: fault-injection тесты + сверка с name-scan/skip оригинала (P0-14). |
| P1-10 real-data sweep | Временный harness `%TEMP%\opencode\p1audit\tool.cpp` (GameVfs + `gl::game::load_level`, линк с `build\src\game\libgl_game.a`,`libgl_script.a`,`libgl_assets.a`,`libminiz.a`). Перебор всех `levels/single/*/*.sef` через `GameVfs::list()`: **SEF total=261, parse_fail=0**, single-entry **247**, **ok=247, fail=0**, distinct packs **152** (temp-harness-derived, not repo-reproducible). Дополнительный `packsweep.cpp` по всем **175** `levels/lvl/*.lvl`: parse LVL + `layer.jpg` decode + статика + маски + LAO/anim + slice → **total=175, bg_ok=175, fatal=0, warn=37** (34 mask-missing — все sentinel `mask_4294967295` — + 3 anim-count). 23 LVL-pack **без SEF**: `l10_4 l16 l29_2 l44_1 l77 l85 tl10 tl13 tl15 tl22 tl23 tl28 tl3 tl36 tl37 tl38 tl39 tl41 tl42 tl43 tl44_1 tl44_2 tl9`. Существующий real-тест: LVL `175/175` parse (P0-14). | **verified** | **0/247** SEF-загрузок fail; **0/175** pack fatal; 0/175 MPSZ≠bg, 0/175 static fail, 0/175 anim missing. 23 LVL не имеют SEF → недостижимы нормальным level-entry (данные, не дефект загрузчика); 3 anim-count mismatch = P1-3. |
| P1-11 скриншот детерминизм/harness | `build\bin\glview_screenshot_tests.exe` (GL_GAME_DIR): **11/11** cases, **3 686 530** assertions, 0 failed. Пинится: PNG существует; размер **1280×720**; число цветов ≥2; относительные пороги `differing_pixels` (`>1000`,`>10000`,`>100`,`>0`); один точный sim-лог `glview sim: frames=625 ticks=312 simulation_ms=9984`; повторные рендеры для детерминизма; hero-wear diff `>500` + `anim_diff>0`. | **partial** | Нет SHA-256/golden-PNG и точных counts/цветов; пороги могут маскировать регрессию; скриншоты во временном каталоге и удаляются. Backlog: закоммитить golden-хэш/счётчики (вопрос: производный от игровых данных артефакт не коммитить как данные). |
| P1-12 маски/триггеры | `level_loader.cpp:152-174` грузит `bitmaps/masks/mask_<lvl.masks[i].number>.csx` (missing → warn+skip; 40 на 247 SEF — все sentinel `mask_4294967295`, 34 на 175 pack); `mask_cells` строится из LVL chunk-слов (`:110-127`); рендер foreground — `select_row_mask_ids` (`mask_selection.cpp`) + `draw_rect_masks` (`level_screen.cpp:837-…`) по A8/D-037. **Не грузятся**: `bitmaps/masks/alt/mask_*.csx` (157 файлов; строка `Client.dll` `levels\pack\%s\bitmaps\masks\alt\mask_%d`) и `bitmaps/triggers/trigger_*.csx`. Триггеры: `BLK_TDSC` → `level.triggers` (`level_loader.cpp:95`); `TriggerRuntime` — только name→enabled для скриптов, спайты не грузятся/рисуются. Оригинал (host `GoldenLand.exe`) содержит путь `levels\pack\%s\bitmaps\triggers\trigger_%d` @ file `0x51a80`, VA `0x484a80`, RVA `0x84a80`; в корпусе **2018** `trigger_*.csx` (`levels/pack/*/bitmaps/triggers/`; 2020 — если считать все пути со словом «trigger», включая `engineres/interface/trigger_glow_map.bmp` и `scripts/.../triggers/*.inv`). | **partial (masks superseded A8/D-037)** | Маски (foreground) — superseded A8/D-037 (загружаются и рисуются); `alt`-маски (условие `[desc+0x8]&1`, Задача 4 §1) и trigger-CSX (2018) не грузятся/не рисуются — backlog (trigger sprite load/render; alt-mask load). |

## Детали P1-10 — метод sweep (временный harness, вне репозитория)

Стенды `%TEMP%\opencode\p1audit\tool.cpp` и `packsweep.cpp` НЕ в репозитории и не
коммитятся. Сборка/запуск (тулчейн из AGENTS):

```powershell
$tools="I:\goldenland2dec\.local\toolchains"; $env:PATH="$tools\llvm-mingw-20261006-ucrt-x86_64\bin;$env:PATH"
# tool.cpp (LevelLoader sweep, GameVfs + gl::game::load_level)
clang++ --target=x86_64-w64-mingw32 -std=c++20 -O2 -DMINIZ_STATIC_DEFINE `
  -I I:\goldenland2dec\src\game\include -I I:\goldenland2dec\src\assets\include `
  -I I:\goldenland2dec\third_party\miniz -I I:\goldenland2dec\build\third_party\miniz `
  -I I:\goldenland2dec\src\script\include "$env:TEMP\opencode\p1audit\tool.cpp" `
  I:\goldenland2dec\build\src\game\libgl_game.a I:\goldenland2dec\build\src\script\libgl_script.a `
  I:\goldenland2dec\build\libgl_assets.a I:\goldenland2dec\build\third_party\miniz\libminiz.a `
  -o "$env:TEMP\opencode\p1audit\tool.exe"
# packsweep.cpp (pack-asset sweep) — та же строка тулчейна/линковки
clang++ --target=x86_64-w64-mingw32 -std=c++20 -O2 -DMINIZ_STATIC_DEFINE `
  -I I:\goldenland2dec\src\game\include -I I:\goldenland2dec\src\assets\include `
  -I I:\goldenland2dec\third_party\miniz -I I:\goldenland2dec\build\third_party\miniz `
  -I I:\goldenland2dec\src\script\include "$env:TEMP\opencode\p1audit\packsweep.cpp" `
  I:\goldenland2dec\build\src\game\libgl_game.a I:\goldenland2dec\build\src\script\libgl_script.a `
  I:\goldenland2dec\build\libgl_assets.a I:\goldenland2dec\build\third_party\miniz\libminiz.a `
  -o "$env:TEMP\opencode\p1audit\packsweep.exe"
$env:PATH="I:\goldenland2dec\build\bin;$env:PATH"
& "$env:TEMP\opencode\p1audit\tool.exe" "I:\Games\Златогорье-2"    # 247/247 ok
& "$env:TEMP\opencode\p1audit\packsweep.exe" "I:\Games\Златогорье-2" # 175/175, fatal=0
# raw stderr (PS 5.1 wraps native stderr records with `&`): use Start-Process
Start-Process -FilePath "$env:TEMP\opencode\p1audit\tool.exe" `
  -ArgumentList "I:\Games\Златогорье-2" -NoNewWindow -Wait `
  -RedirectStandardOutput "$env:TEMP\opencode\p1audit\sweep.out" `
  -RedirectStandardError  "$env:TEMP\opencode\p1audit\sweep.err"
```

`packsweep` **обходит** `load_level`: он напрямую разбирает LVL, декодирует
`layer.jpg`/static/mask/anim и режет кадры по LAO, **без** `build_walk_grid` и
без SEF/door/person-загрузки. Поэтому «0/175 pack fatal» — это **asset-level**
проверка, а не полный loader; полный loader-путь покрыт только 247 SEF (152
pack). 14 SEF вне `levels/single`: `levels/multiplayer/*/*.sef` (261 − 247 = 14) —
они `parse_sef`-проверены (parse_fail=0), но не прогонялись через `load_level`.

Вывод (temp-harness-derived, not repo-reproducible):

```
SEF total=261 parse_fail=0 distinct_sef_packs=152
LEVELS single=247 ok=247 fail=0 distinct_lvl_packs=175
LVL packs not referenced by any SEF: l10_4 l16 l29_2 l44_1 l77 l85 tl10 tl13 tl15 tl22 tl23 tl28 tl3 tl36 tl37 tl38 tl39 tl41 tl42 tl43 tl44_1 tl44_2 tl9
PACKS total=175 bg_ok=175 fatal=0 warn=37
```

Warnings load-sweep (**44**): **40** `skipping mask ... file not found` (все 40 —
sentinel `mask_4294967295`/`0xFFFFFFFF`), 3 `animation count mismatch`
(`l3_2/l4_1/l4_2`), 1 `person ... no usable route`.

## P1-8/P1-12 — импорты/строки (статика)

- `Client.dll` импорты: `ADVAPI32, Dare.dll, DDRAW (DirectDrawCreateEx),
  GDI32 (TextOutA/SetTextColor/SetBkMode/SetPixel/LineTo/CreateFontA/SetMapMode/…),
  KERNEL32, USER32, WINMM`. Ни `d3d*`, ни `d3d8/9`; `GoldenLand.exe`/`Server.dll`
  — без `ddraw/gdi32/d3d`.
- `Client.dll` строки: `levels\pack\%s\bitmaps\masks\mask_%d`,
  `…\masks\alt\mask_%d`, `…\animated\anim_%d`, `…\static\static_%d`
  (список — Задача 4 §1). `GoldenLand.exe` строка `…\triggers\trigger_%d`
  @ file `0x51a80` (VA `0x484a80`, RVA `0x84a80`).

## Files changed / commit / encoding

- Дописан раздел `P1-6…P1-12` в `docs/research/parity-audit-p0-p1-2026-12-13.md`.
- Обновлены строки P1-6…P1-12 в `docs/research/parity-matrix.md`.
- Production-код/тесты не менялись; временные стенды — вне репозитория
  (`%TEMP%\opencode\p1audit\`), не коммитятся.
- Кодировка UTF-8 без BOM, `nul=0`; проверка — `nul=0`, `bom=False`.
- Commit: `docs: audit P1-6..P1-12 (grid/camera/renderer/errors/real-data)`.

## Open questions / concerns

- **P1-7:** viewer-камера ≠ игровая (follow hero); точная формула оригинальной
  камеры не извлечена → backlog **P10**, parity не заявляется.
- **P1-8:** оригинальный путь DirectDraw+GDI подтверждён импортами, но Blt-флаги
  (nearest/colorkey) и GDI-текст не изолированы; CSX alpha 0/255 делает BLEND
  эквивалентным colorkey.
- **P1-9:** fault-injection тестов нет; ADSC/LAO mismatch задействован (3 уровня),
  но не запинен; missing LAO / bad static / MPSZ≠bg / door-miss отсутствуют в
  корпусе.
- **P1-10:** 23 LVL-pack не имеют SEF (недостижимы через level-entry); 3 уровня
  с anim-count mismatch = P1-3. Sweep — 0/247 SEF, 0/175 pack.
- **P1-11:** нет SHA-256/golden-counts; только относительные diff-пороги + один
  точный sim-лог.
- **P1-12:** `alt`-маски (157) и trigger-CSX (2018) не грузятся/не рисуются;
  маски подтверждены A8/D-037.

---

# Итог P0–P1 (closure, 2026-12-13)

Закрытие аудита 32 строк `parity-matrix` (P0-1…P0-20, P1-1…P1-12) после Задач
1–5. Production-код и тесты не менялись; расхождения заведены в
`STATUS.md` → `P0–P1 audit backlog (2026-12-13)` (D-138).

## Счётчики статусов (32 строки)

Live tally (updated 2026-12-14, D-141): **19 verified / 11 partial / 1 unverified /
0 contradicted / 1 superseded (32)**.

Snapshots: D-138 16/12/1/2/1 → D-139 (P0-7) 17/12/1/1/1 → D-140 (P1-3) 18/12/1/0/1
→ D-141 (2026-12-14) **19/11/1/0/1**. D-141 moved **P0-19** `partial`→`verified`.
**P0-16** was already `verified (parse)` pre-fix, so its closure tightens the row
label to `verified` without changing the count; the plan's projected 20/10 assumed
P0-16 was still `partial` (it was not — see caveat below).

| Статус | P0 | P1 | Всего |
|---|---:|---:|---:|
| verified | 14 | 5 | **19** |
| partial | 6 | 5 | **11** |
| unverified | 0 | 1 | **1** |
| missing | 0 | 0 | **0** |
| contradicted | 0 | 0 | **0** |
| superseded | 0 | 1 | **1** |
| **Итого** | **20** | **12** | **32** |

> **Caveat (tally):** (1) verified 19 includes P1-1 whose `layer.bmp` fallback is
> unimplemented (functionally partial), so it is not a full-parity tally.
> (2) P0-16 was pre-fix `verified (parse)` (parse confirmed, `delay==0` behaviour
> divergent); D-141 removes the divergence and the label becomes `verified`, but
> since it was not in the partial bucket the total rises only by P0-19 (18→19).
> (3) P1-4 stays `partial`: its `delay==0` half is fixed by D-141, but the
> `elapsed` origin (port `simulation_clock_ms_` runs from app start and is not
> reset per level) still phase-shifts vs the original's load-time `start`, so it
> is not closed here.

Детализация:
- **P0 verified (14):** P0-1, -2, -4, -6, -7, -8, -10, -11, -13, -14, -15, -16, -17, -19.
- **P0 partial (6):** P0-3, -5, -9, -12, -18, -20.
- **P0 contradicted (0):** P0-7 closed 2026-12-13 (D-139).
- **P1 verified (5):** P1-1, -2, -3, -6, -10.
- **P1 partial (5):** P1-4, -8, -9, -11, -12.
- **P1 unverified (1):** P1-7 (vs original).
- **P1 contradicted (0):** P1-3 closed 2026-12-13 (D-140).
- **P1 superseded (1):** P1-5 (A7/A8).

## Список расхождений

- **P0-7 (closed 2026-12-13, D-139):** CSX transparent-index. Оригинал `0x12006cb4`
  берёт **наименьший** палитро-индекс `==transparent_color`, иначе оставляет 0.
  Порт до фикса брал `bgr&0xFF` (fallback) и **наибольший** дубликат; теперь —
  ascending first full-u32 match, 0 on miss. Corpus 257/19704 (RGBA 203)
  структурно устранён; запинено `tests/assets/test_csx_real.cpp` (19704/252/5).
- **P1-3 (closed 2026-12-13, D-140):** ADSC `number` → `anim_<number>.csx` +
  `lao[number]`, одна копия на описание (`Client.dll` `0x1202da47/57`, loader
  `0x1202aeb6/adac`). Порт до фикса — sorted-index + `min(count,lao)`, ломал
  `l3_2/l4_1/l4_2/l89_1_a`; теперь грузит `anim_<number>`+`lao[number]` по
  `description.number` (cache, дубли в каждой позиции, out-of-range →
  `lao.back()`, stale inferred). Запинено `l1_1/l3_2/l4_1/l4_2/l89_1_a`.
- **P0-19 (closed 2026-12-14, D-141):** floor-нарезка (`idiv 0x120215f7`),
  остаток отброшен, короткого последнего кадра нет; unit `test_csx_frames.cpp`
  (2×6/4→1; 2×5/2→2). Retail 0/83 неделимых высот → данных не меняет;
  `l89_1_a` `anim_4` (41700/834=50) без изменений. Pre-fix: порт ceil + short
  last frame. Residual: `frame_height > image.height` — порт-защита.
- **P0-16 (closed 2026-12-14, D-141):** `delay_ms==0 → 1` в
  `animation_frame_index` (`0x12021721`/`0x1202182a`); unit `test_animation.cpp`
  (`(0,0,4)==0`, `(1,0,4)==1`, `(4,0,4)==0`, `(501,0,4)==1`). Retail 0/84
  нулевых delay. Pre-fix: порт рисовал кадр 0.
- **P1-4 (partial, not closed):** `delay==0` половина закрыта D-141; `elapsed`
  origin — порт `simulation_clock_ms_` от старта приложения (не сбрасывается на
  загрузке уровня) → постоянный сдвиг фазы vs load-time `start` оригинала.
- **P1-1 (verified; layer.bmp fallback missing):** `layer.bmp` fallback
  (`0x12124ca8`/`0x1202b419`) не реализован; retail 175/175 `layer.jpg` → 0.
- **P1-8 (partial):** DirectDraw-Blt фильтрация/colorkey и GDI-текст статически
  не изолированы (импорты DDRAW+GDI32 подтверждены).
- **P1-9 (partial):** 44 warning на корпусе (40 sentinel-mask, 3 anim-count,
  1 person); нет fault-injection тестов.
- **P1-11 (partial):** 11/11 screenshot, но нет SHA-256/golden-counts.
- **P1-12 (partial):** `alt/mask_*` (157) и `trigger_*.csx` (2018) не
  грузятся/не рисуются (foreground-маски superseded A8/D-037).
- **P1-7 (unverified vs original):** viewer-камера (clamp/pan/zoom) ≠ игровая
  hero-follow; backlog **P10**.

## Заключение

P0 `[x]` остаётся (форматы подтверждены на корпусе; открытое — robustness-политика;
P0-7 закрыт 2026-12-13, D-139; P0-19/P0-16 закрыты 2026-12-14, D-141). P1 `[~]`:
загрузчик/рендер функциональны; P1-3 (ADSC maps) закрыт 2026-12-13 (D-140),
остаются P1-7/P1-8/P1-12 (рендер/камера), P1-4 (origin сдвиг фазы) и тест-гэпы
P1-9/P1-11. Все пункты имеют evidence (файл/SHA/RVA, data 0/N, тест или decision).
