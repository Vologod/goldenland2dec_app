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
