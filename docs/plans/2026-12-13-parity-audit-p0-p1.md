# P0–P1 parity audit — implementation plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Заново подтвердить 32 строки `parity-matrix` (P0-1…P0-20, P1-1…P1-12) по оригиналу, данным и текущему порту; обновить matrix/STATUS и сформировать backlog. Production-код не меняется.

**Architecture:** Один research-отчёт `docs/research/parity-audit-p0-p1-2026-12-13.md` наполняется по задачам; каждая задача — группа форматов/рендера: data-sweep (0/N), статическая сверка оригинала (RVA/инструмент), сверка порта/тестов, обновление строк matrix. Closure — STATUS backlog и D-138.

**Tech Stack:** PowerShell 5.1, `llvm-objdump`/`llvm-strings`/`llvm-readobj`, `glpak`, existing tests (`gl_assets_*`, `glview_screenshot_tests`), `GameVfs`/`parse_lvl`.

## Global Constraints

- Оригинал — источник истины. Каждый пункт: `verified/partial/unverified/missing/contradicted/superseded` + evidence (файл/SHA-256/RVA или data 0/N, или test/decision). Без догадок.
- Production-код не меняется; расхождения — в STATUS backlog (P0/P1/P2/P3) с acceptance/проверкой/зависимостями.
- Данные игры не коммитить; в отчёте — только counts/hash/пути. Docs UTF-8 без BOM (`nul=0`), markdown через `write`/`edit`.
- Static-инструменты: `$od=...\llvm-objdump.exe`; `$st=...\llvm-strings.exe`; `$rb=...\llvm-readobj.exe`. Декомпил — только с дизасм-проверкой.
- Mapping file-offset→VA (32-bit PE): найти секцию, где `PointerToRawData ≤ off < PointerToRawData+RawDataSize`; `RVA = VirtualAddress + (off - PointerToRawData)`; `VA = ImageBase + RVA`. ImageBase: `Client.dll 0x12000000`, `Server.dll 0x14000000`, `GoldenLand.exe 0x00400000`, `dare.dll 0x10000000`.
- Focused real-тесты как evidence; полный `ctest` не обязателен (код не меняется), но тесты, на которые ссылается evidence, должны быть реально прогнаны.
- Коммит после каждой задачи. Не пушить без указания. Manual visual gates — пользователь.

**Toolchain:**

```powershell
$tools="I:\goldenland2dec\.local\toolchains"
$env:PATH="$tools\llvm-mingw-20261006-ucrt-x86_64\bin;$tools\ninja;$tools\cmake\cmake-4.4.4-windows-x86_64\bin;$env:PATH"
$env:GL_GAME_DIR="I:\Games\Златогорье-2"
$od="$tools\llvm-mingw-20261006-ucrt-x86_64\bin\llvm-objdump.exe"
$st="$tools\llvm-mingw-20261006-ucrt-x86_64\bin\llvm-strings.exe"
$rb="$tools\llvm-mingw-20261006-ucrt-x86_64\bin\llvm-readobj.exe"
$gd="I:\Games\Златогорье-2"
```

---

### Task 1: PAK / VFS / cp1251 (P0-1…P0-6)

**Files:**
- Modify: `docs/research/parity-audit-p0-p1-2026-12-13.md` (создать)
- Modify: `docs/research/parity-matrix.md` (P0-1…P0-6)

**Interfaces:**
- Consumes: `glpak`, `pak.cpp`, `vfs.cpp`, `cp1251.cpp`, unit/real tests.
- Produces: строки P0-1…P0-6 с evidence и статусами.

- [ ] **Step 1: Зафиксировать бинарники и архивы**

```powershell
Get-FileHash "$gd\GoldenLand.exe","$gd\Client.dll","$gd\Server.dll" -Algorithm SHA256
Get-ChildItem "$gd\Data\*.pak" | Get-FileHash -Algorithm SHA256 | Select-Object Hash,Path
build\bin\glpak.exe info $gd
build\bin\glpak.exe list $gd > "$env:TEMP\gl-list.txt"
(Get-Content "$env:TEMP\gl-list.txt").Count
```

Записать SHA-256 всех `.pak` (закрывает P0-1 «нет SHA-256»).

- [ ] **Step 2: PAK/FAT/payload (P0-1/P0-2/P0-3)**

```powershell
Get-Content src\assets\src\pak.cpp
& $st -t x "$gd\GoldenLand.exe" 2>$null | Select-String -Pattern "PAK t|\.pak"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn "$gd\GoldenLand.exe" 2>$null | Select-String -Pattern "PAK t"
```

Сверить: magic/count/FAT; `mode==0` raw, `mode==1` zlib; как оригинал трактует
`mode!=1` (найти ветку лоадера по xref `PAK t`/`.pak`); лимиты/дубликаты —
поведение оригинала или port choice. Sweep: распаковать все 16 архивов и
сверить суммы:

```powershell
build\bin\glpak.exe extract $gd --all --out "$env:TEMP\gl-full"
```

Записать `extracted N file(s)` и 0 ошибок.

- [ ] **Step 3: VFS precedence (P0-4)**

```powershell
Get-Content src\assets\src\vfs.cpp | Select-Object -First 220
```

Проверить по оригиналу: какие `*.pak` монтируются (`*.update.N.pak` overlay,
base), порядок; найти в `GoldenLand.exe` список `*.pak`/строки update. Если
статически не изолируется — `unverified` с выполненным поиском и backlog.

- [ ] **Step 4: casefold/cp1251 (P0-5/P0-6)**

```powershell
Get-Content src\assets\src\cp1251.cpp | Select-Object -First 210
build\bin\gl_assets_tests.exe --test-case="*cp1251*,*vfs*" --success
```

Проверить: `\`→`/`, casefold UTF-8/cp1251 (D-011), имена в архивах (ASCII?).
`build\bin\glpak.exe list $gd | Select-String -Pattern '[А-Яа-я]'` — есть ли
кириллица в путях. Записать bytes `0x98` случай.

- [ ] **Step 5: Дописать research P0-1…P0-6**

Создать отчёт с шапкой (files/SHA/ImageBase) и таблицей по каждой строке:
пункт, evidence (RVA/data/test), статус, пробел. Пример шапки:

```markdown
# Parity audit P0–P1 (assets/render) — re-verification

Дата: 2026-12-13. Спека: `docs/specs/2026-12-13-parity-audit-p0-p1-design.md`.

## 0. Файлы / ревизии

| Файл | SHA-256 | ImageBase |
|---|---|---|
| `GoldenLand.exe` | ... | `0x00400000` |
| `Client.dll` | ... | `0x12000000` |
| `Server.dll` | ... | `0x10000000` |

`.pak` SHA-256: (таблица/hash:name).

## P0-1…P0-6 — PAK/VFS/cp1251
(таблица: ID, evidence, статус, пробел)
```

- [ ] **Step 6: Matrix и коммит**

Обновить P0-1…P0-6: статусы и ссылки (актуальные `pak.cpp`/`vfs.cpp`/
`cp1251.cpp` lines). Коммит:

```powershell
git add docs/research/parity-audit-p0-p1-2026-12-13.md docs/research/parity-matrix.md
git commit -m "docs: audit P0-1..P0-6 (PAK/VFS/cp1251)"
```

---

### Task 2: CSX / SDB / ITM / images (P0-7…P0-13)

**Files:**
- Modify: `docs/research/parity-audit-p0-p1-2026-12-13.md`
- Modify: `docs/research/parity-matrix.md` (P0-7…P0-13)

**Interfaces:**
- Consumes: `csx.cpp`, `sdb.cpp`, `itm.cpp`, `image.cpp`; real/unit tests.
- Produces: строки P0-7…P0-13.

- [ ] **Step 1: Data sweep counts**

```powershell
$list="$env:TEMP\gl-list.txt"
"csx=$((Select-String -Path $list -Pattern '\.csx$').Count)"
"bmp=$((Select-String -Path $list -Pattern '\.bmp$').Count)"
"sdb=$((Select-String -Path $list -Pattern '\.sdb$').Count)"
"itm=$((Select-String -Path $list -Pattern '\.itm$').Count)"
"anim_csx=$((Select-String -Path $list -Pattern 'anim_.*\.csx$').Count)"
```

Сверить с заявленными 19 704 CSX / 315 SDB / 1848 ITM / 1938 BMP.

- [ ] **Step 2: CSX (P0-7/P0-8/P0-9)**

```powershell
Get-Content src\assets\src\csx.cpp
& $st -t x "$gd\Client.dll" 2>$null | Select-String -Pattern "\.csx$|\.csx"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn "$gd\Client.dll" 2>$null | Select-String -Pattern "\.csx"
```

Найти оригинальный CSX-декодер (xref строки `.csx`), сверить заголовок,
палитру/transparent, RLE `0x69..0x6C`, лимиты. Пиксельная сверка: декодировать
несколько CSX портом и сверить размеры/индексы палитры с ручным разбором
байтов (0/N на выборке). Если декодер не изолируется — `partial/unverified`
с поиском и backlog.

- [ ] **Step 3: SDB (P0-10)**

```powershell
Get-Content src\assets\src\sdb.cpp
& $st -t x "$gd\GoldenLand.exe" 2>$null | Select-String -Pattern "sdb"
build\bin\glpak.exe decode-sdb $gd --file sdb\items\tech_names.sdb --out "$env:TEMP\tech.txt"
```

Проверить подпись/XOR `0xAA`, counts, дубликаты; есть ли реальные `.sdb` без
подписи (`glpak extract` + анализ первых 4 байт по всем 315).

- [ ] **Step 4: ITM (P0-11/P0-12)**

```powershell
Get-Content src\assets\src\itm.cpp
build\bin\glpak.exe list $gd --archive items.pak | Select-String -Pattern "\.itm$" | Measure-Object
& $st -t x "$gd\GoldenLand.exe" 2>$null | Select-String -Pattern "items\\data|\.itm"
```

Сверить условные блоки по типам с оригиналом/корпусом; неизвестный тип/хвост
(padding) — проверить на 1848 файлах: tail-байты после разбора (0/N).

- [ ] **Step 5: images (P0-13)**

```powershell
Get-Content src\assets\src\image.cpp
Get-ChildItem "$env:TEMP\gl-full" -Recurse -Filter *.bmp | Measure-Object
```

Прогнать декодирование всех 1938 BMP (или через существующий тест; если
нет — PowerShell/тест на `decode_image`), записать 0/N failures. Сверить
формат с оригиналом (GDI/DirectDraw) статически или `partial`.

- [ ] **Step 6: Research, matrix, коммит**

Дописать P0-7…P0-13; обновить matrix; коммит:

```powershell
git add docs/research/parity-audit-p0-p1-2026-12-13.md docs/research/parity-matrix.md
git commit -m "docs: audit P0-7..P0-13 (CSX/SDB/ITM/images)"
```

---

### Task 3: LVL / LAO / SEF / PAD / frames / CS-save (P0-14…P0-20)

**Files:**
- Modify: `docs/research/parity-audit-p0-p1-2026-12-13.md`
- Modify: `docs/research/parity-matrix.md` (P0-14…P0-20)

**Interfaces:**
- Consumes: `lvl.cpp`, `walk_grid.cpp`, `lao.cpp`, `sef.cpp`, `pad.cpp`, `csx_frames.cpp`, `cs.cpp`, `person_script.cpp`, `save.cpp`; real tests.
- Produces: строки P0-14…P0-20.

- [ ] **Step 1: Counts + real tests**

```powershell
$list="$env:TEMP\gl-list.txt"
"lvl=$((Select-String -Path $list -Pattern '\.lvl$').Count)"
"lao=$((Select-String -Path $list -Pattern '\.lao$').Count)"
"sef=$((Select-String -Path $list -Pattern '\.sef$').Count)"
"pads=$((Select-String -Path $list -Pattern '\.pad$').Count)"
"layer=$((Select-String -Path $list -Pattern 'layer\.jpg$').Count)"
$env:GL_GAME_DIR=$gd
build\bin\gl_assets_real_tests.exe --test-case="*level*,*lao*,*sef*,*person*" --success
```

- [ ] **Step 2: LVL/LAO (P0-14/P0-15/P0-16)**

```powershell
Get-Content src\assets\src\lvl.cpp | Select-Object -Skip 180 -First 140
Get-Content src\game\src\walk_grid.cpp
Get-Content src\assets\src\lao.cpp
& $st -t x "$gd\GoldenLand.exe" 2>$null | Select-String -Pattern "BLK_"
```

Проверить 12 блоков/точный payload на 175 (существующий тест), walk-grid
0/51520 (live-факт в `p4b2-walkability-pathfinding.md`), LAO `(height,delay)`
33/33; `delay` единица — попытаться извлечь из `Client.dll` (см. Task 4).

- [ ] **Step 3: SEF (P0-17)**

```powershell
Get-Content src\assets\src\sef.cpp | Select-Object -Skip 360 -First 140
build\bin\gl_assets_real_tests.exe --test-case="*sef*" --success
```

Сверить `pack/persons/cell_groups`, лексер, неизвестные блоки, Person-поля
(261/261). Отметить, что синтаксис — port/editor, не бинарник.

- [ ] **Step 4: PAD (P0-18)**

```powershell
Get-Content src\assets\src\pad.cpp | Select-Object -Skip 160 -First 120
build\bin\gl_assets_real_tests.exe --test-case="*pad*" --success
```

Sweep 2450 анимаций/276 персон: counts, trailer, mask/crops/shadow; 0/N
failures. Если тест пинит только `animations > 0` — зафиксировать как пробел.

- [ ] **Step 5: CSX frames (P0-19) и CS/save (P0-20)**

```powershell
Get-Content src\assets\src\csx_frames.cpp
build\bin\gl_assets_real_tests.exe --test-case="*frames*" --success
# P0-20: только статус/ссылки; evidence относится к P3a/P4a
Get-Content src\assets\src\cs.cpp | Select-Object -First 60
```

Проверить 84 `anim_*.csx`: вертикальные кадры по LAO heights, последний
короткий кадр; 0/N. P0-20 — отметить как cross-reference (вне P0/P1).

- [ ] **Step 6: Research, matrix, коммит**

```powershell
git add docs/research/parity-audit-p0-p1-2026-12-13.md docs/research/parity-matrix.md
git commit -m "docs: audit P0-14..P0-20 (LVL/LAO/SEF/PAD/frames/CS)"
```

---

### Task 4: P1 loader / statics / animations (P1-1…P1-5)

**Files:**
- Modify: `docs/research/parity-audit-p0-p1-2026-12-13.md`
- Modify: `docs/research/parity-matrix.md` (P1-1…P1-5)

**Interfaces:**
- Consumes: `level_loader.cpp`, `level_screen.cpp`, `animation.cpp`; `Client.dll` xrefs.
- Produces: строки P1-1…P1-5; разрешение P1-3 `contradicted`.

- [ ] **Step 1: Static path strings и xrefs**

```powershell
& $st -t x "$gd\Client.dll" 2>$null | Select-String -Pattern "bitmaps\\masks|bitmaps\\animated|bitmaps\\static|bitmaps\\layer|anim_%d|static_%d|layer\.jpg"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x1202aa00 --stop-address=0x1202b500 "$gd\Client.dll" 2>$null
```

Ожидаемые xrefs (file-offset→VA по §Global Constraints): `0x1202ab77`
`mask_%d`, `0x1202aeb8` `anim_%d`, `0x1202b072` `static_%d`, `0x1202b3d5`
`layer.jpg`. Разобрать, как загрузчик берёт `number/name` для anim/static
(это ключ к P1-2/P1-3), и подтвердить/опровергнуть порт.

- [ ] **Step 2: P1-1/P1-2**

```powershell
Get-Content src\game\src\level_loader.cpp | Select-Object -First 215
Get-Content src\game\src\level_screen.cpp | Select-Object -Skip 315 -First 40
```

Сверить SEF→pack→LVL→layer; static `static_<number>` и порядок/anchor.
Записать точное правило из дизасма (если найдено) или `partial` с пробелом.

- [ ] **Step 3: P1-3 contradiction**

```powershell
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x1202ae00 --stop-address=0x1202b200 "$gd\Client.dll" 2>$null
Get-Content src\game\src\level_loader.cpp | Select-Object -Skip 140 -First 80
```

Определить, использует ли оригинал `BLK_ADSC number/name` или индекс
`sorted[i]`; проверить на `l3_2/l4_1/l4_2/l89_1_a` (данные: counts/имена).
Если порт отклоняется — зафиксировать точное правило и backlog-задачу;
статус `contradicted` (с правилом) или `verified` (если порт совпал).

- [ ] **Step 4: P1-4/P1-5 timing/order**

```powershell
& $st -t x "$gd\Client.dll" 2>$null | Select-String -Pattern "gv_anim_speed"
Get-Content src\render\src\animation.cpp
# D-036 RVAs: statics 0x2d53c, LAO 0x2d984, visible 0xc8e68, passes 0x2e094/0x2e148, cmp 0x2bbdc
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x1202d500 --stop-address=0x1202da00 "$gd\Client.dll" 2>$null
```

Сверить тайминг (`delay` единица, `delay==0`) и порядок (A7/A8 уже
verified; P1-5 `superseded`). Записать `partial/unverified` с точным
пробелом, если не пиннится.

- [ ] **Step 5: Research, matrix, коммит**

```powershell
git add docs/research/parity-audit-p0-p1-2026-12-13.md docs/research/parity-matrix.md
git commit -m "docs: audit P1-1..P1-5 (loader/statics/animations)"
```

---

### Task 5: P1 grid / camera / renderer / errors / real-data (P1-6…P1-12)

**Files:**
- Modify: `docs/research/parity-audit-p0-p1-2026-12-13.md`
- Modify: `docs/research/parity-matrix.md` (P1-6…P1-12)

**Interfaces:**
- Consumes: `level_screen.cpp`, `camera.cpp`, `sdl_context.cpp`, `texture.cpp`, `level_loader.cpp`, `tools/glview`.
- Produces: строки P1-6…P1-12.

- [ ] **Step 1: Grid/positioning (P1-6)**

```powershell
Get-Content src\render\src\level_screen.cpp | Select-Object -First 40
Get-Content src\game\src\person_movement.cpp | Select-String -Pattern "12|9|18|24"
```

Сверить 12×9/24×18 для статики/фона (Person live already verified).
Записать `partial` с пробелом, если только Person.

- [ ] **Step 2: Camera (P1-7)**

```powershell
Get-Content src\render\src\camera.cpp
Get-Content tools\glview\main.cpp | Select-Object -Skip 290 -First 60
```

Сверить clamp/pan/zoom с оригиналом (камера следует за героем) — вероятно
`unverified vs original`, viewer-поведение; backlog P10.

- [ ] **Step 3: Renderer/textures (P1-8)**

```powershell
Get-Content src\platform\src\sdl_context.cpp | Select-Object -First 60
Get-Content src\render\src\texture.cpp | Select-Object -Skip 45 -First 40
& $rb --coff-imports "$gd\GoldenLand.exe" 2>$null | Select-String -Pattern "ddraw|gdi32|d3d"
& $rb --coff-imports "$gd\Client.dll" 2>$null | Select-String -Pattern "ddraw|gdi32|d3d"
```

Проверить nearest/blend vs DirectDraw/GDI; если оригинальный путь не
изолируется — `partial` с backlog.

- [ ] **Step 4: Errors/real-data/screenshot (P1-9/P1-10/P1-11)**

```powershell
Get-Content src\game\src\level_loader.cpp | Select-Object -Skip 70 -First 140
$env:GL_GAME_DIR=$gd
build\bin\glview_screenshot_tests.exe
```

P1-9: проверить policy fatal vs warning+skip; P1-10: нужен sweep 175
уровней — если теста нет, запустить `glview --level` по всем (или
задокументировать отсутствие sweep как backlog); P1-11: screenshot
determinism/harness — зафиксировать текущее покрытие.

- [ ] **Step 5: Masks (P1-12)**

```powershell
Get-Content src\game\src\level_loader.cpp | Select-String -Pattern "mask|trigger"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x1202ab00 --stop-address=0x1202ac00 "$gd\Client.dll" 2>$null
```

Проверить, грузятся ли `mask_*.csx`/`trigger_*.csx`; P1-12 `superseded` A8
(маски P4/A8), триггеры — отдельно. Записать фактическое состояние.

- [ ] **Step 6: Research, matrix, коммит**

```powershell
git add docs/research/parity-audit-p0-p1-2026-12-13.md docs/research/parity-matrix.md
git commit -m "docs: audit P1-6..P1-12 (grid/camera/renderer/errors/real-data)"
```

---

### Task 6: Closure — STATUS backlog, D-138, matrix summary

**Files:**
- Modify: `docs/STATUS.md`
- Modify: `docs/PROJECT.md`
- Modify: `docs/DECISIONS.md`
- Modify: `docs/research/parity-audit-p0-p1-2026-12-13.md`

**Interfaces:**
- Consumes: результаты Tasks 1–5.
- Produces: backlog, D-138, итоговая сводка.

- [ ] **Step 1: Итоговая таблица 32 строк**

В отчёт добавить сводку: статус каждого P0/P1, counts verified/partial/
unverified/missing/contradicted/superseded; список расхождений.

- [ ] **Step 2: STATUS backlog**

Добавить раздел `## P0–P1 audit backlog (2026-12-13)` с таблицей:
ID, приоритет (P0/P1/P2/P3), подсистема, evidence, acceptance, проверка,
зависимости. Приоритеты: P0 — неверное поведение (например, P1-3), P1 —
кампанийный паритет, P2 — robustness/UI, P3 — docs. Каждый пробел из
отчёта — строка.

- [ ] **Step 3: PROJECT/D-138**

- PROJECT: P0/P1 статусы и ссылка на аудит.
- D-138: политика и результат ре-верификации; ключевые находки; что
  осталось unverified/backlog.

```markdown
| D-138 | 2026-12-13 | P0–P1 re-verification: 32 matrix rows checked against the original binaries/data and current port. <итог: N verified / N partial / ...>; discrepancies filed in STATUS backlog. Production code unchanged. | Program per D-124; evidence in parity-audit-p0-p1-2026-12-13.md. |
```

- [ ] **Step 4: Encoding и коммит**

```powershell
foreach ($p in 'docs\STATUS.md','docs\PROJECT.md','docs\DECISIONS.md','docs\research\parity-audit-p0-p1-2026-12-13.md','docs\research\parity-matrix.md') {
  $b=[IO.File]::ReadAllBytes($p); "$p nul=$((($b|?{$_ -eq 0}).Count)) bom=$($b.Length -ge 3 -and $b[0] -eq 0xEF -and $b[1] -eq 0xBB -and $b[2] -eq 0xBF)"
}
git add docs/STATUS.md docs/PROJECT.md docs/DECISIONS.md docs/research/parity-audit-p0-p1-2026-12-13.md docs/research/parity-matrix.md
git commit -m "docs: close P0-P1 parity audit and backlog"
```

---

## Self-Review (выполнено автором плана)

- **Spec coverage:** 32 строки распределены по Tasks 1–5; closure — Task 6.
- **Placeholders:** нет `TBD/TODO`; шаги содержат команды/файлы/ожидаемые
  counts или явное «записать unverified с поиском» (метод аудита, не
  заглушка).
- **Type consistency:** статусы/поля отчёта одинаковы во всех задачах;
  P1-3 contradiction имеет отдельный шаг.
- **Data sweeps:** counts берутся из `glpak list` и существующих тестов;
  все заявленные числа (19704/315/1848/1938/2450/33/261/175/84/175)
  проверяются или фиксируются как непроверенные.
