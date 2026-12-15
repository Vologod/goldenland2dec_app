# P1-12c door visual open/close — research plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Статически/данными определить, как оригинал меняет видимый арт двери при open/close (помимо alt-маски/`.ssh`-звука); outcome A/B/C и документы. Production-код не меняется.

**Architecture:** Один research-отчёт `docs/research/doors-visual-open-close.md` (обновление/расширение): разбор класса двери в `Client.dll`, `EF_DOOR`/Server-путь, статики/анимации/LVL, скрипты/нативы, data-inventory по `l6_2_2`/корпусу, сравнение с портом; затем docs/closure.

**Tech Stack:** llvm-objdump/strings, GameVfs/parse_lvl/parse_sef, temp-harness (не коммитится).

## Global Constraints

- Оригинал — источник истины; evidence: файл/SHA/RVA/инструкции/data 0/N/live; декомпил только с дизасм-проверкой.
- Production-код не меняется; docs-only.
- Не коммитить данные/временные harnesses; docs UTF-8 no BOM.
- Не пушить без указания.

**Toolchain:**

```powershell
$tools="I:\goldenland2dec\.local\toolchains"
$env:PATH="$tools\llvm-mingw-20261006-ucrt-x86_64\bin;$tools\ninja;$tools\cmake\cmake-4.4.4-windows-x86_64\bin;$env:PATH"
$env:GL_GAME_DIR="I:\Games\Златогорье-2"
$od="$tools\llvm-mingw-20261006-ucrt-x86_64\bin\llvm-objdump.exe"
$st="$tools\llvm-mingw-20261006-ucrt-x86_64\bin\llvm-strings.exe"
```

---

### Task 1: Research — door class, EF_DOOR, static/anim, scripts, data

**Files:**
- Modify: `docs/research/doors-visual-open-close.md`

- [x] **Step 1: Evidence baseline**

Зафиксировать SHA-256 и ImageBase `Client.dll`, `Server.dll`, `GoldenLand.exe`
(`llvm-objdump -p` / `Get-FileHash`). Проверить, какие функции уже разобраны в
`docs/research/p1-12-alt-masks-triggers.md` и `p6a11-door-state.md`.

- [x] **Step 2: Двухсостоянийный класс двери (`Client.dll`)**

Дизасм:

```powershell
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x12039000 --stop-address=0x12039600 "$env:GL_GAME_DIR\Client.dll"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x12038d38 --stop-address=0x12038d94 "$env:GL_GAME_DIR\Client.dll"
```

Определить: vtable/поля объекта, ctor `0x12039410`, update `0x12039190`,
что ещё (кроме `FUN_12038d38`/alt-бита и `.ssh`) он читает/пишет/рисует;
строки/пути ассетов, которые он адресует; есть ли sprite/animation/static
visibility/скрытие. Записать инструкции/смещения/VA.

- [x] **Step 3: `EF_DOOR` — Server и Client**

Server: `RS_SetDoorState` `0x41c74` → `FUN_14029388` → `FUN_14024228`;
factory/reader `EF_DOOR` (`FUN_1405c83c`, `FUN_140242f4`), `BT_ENTS` тип
`0x20`. Что сервер шлёт клиенту при изменении состояния (если сеть/событие)
и как клиент узнаёт open/close.

Client: dispatch `0x1202e148` (pass 7) / `0x1202e094` (pass 2), baseline
`FUN_1202bab0` (`+0x3c4`), фабрика/тип `0x20` в `Client.dll`. Есть ли
отрисовка типа `0x20` и какой спрайт/ассет/поля она использует. Записать
ветки/инструкции или `unverified`.

- [x] **Step 4: Статики/анимации/LVL**

`FUN_1202d53c` (statics) и `0x1202d984` (LAO): есть ли у статиков флаг
видимости/состояния/подмены спрайта, кто его выставляет. Проверить
`BLK_SDSC`/`BLK_DOOR`/SEF `doors`: связь static ↔ door по имени/координатам/
cell group; `script_name`, `cells_name`, `literary_name_*` в данных.
Записать факты.

- [x] **Step 5: Скрипты/нативы**

Искать в `Client.dll`/`Server.dll`/`GoldenLand.exe` и `.cs`/`.scr` двери:
`SetDoorState`, `bOpenDoor`, триггеры `T9..T23` (`l6_2_2`), любые
native/события меняющие визуал двери кроме состояния. Ответить, есть ли
отдельный visual-native.

- [x] **Step 6: Data inventory**

Временный harness (вне repo, `%TEMP%`) по `l6_2_2` и корпусу 175 LVL/SEF:
- двери/статические объекты/триггеры/имена;
- кандидаты ассетов open/close (CSX/anim/фон) в паках `l6_2_2` и др.;
- соответствие door → static/entity/cells (0/N counts).
Записать counts и примеры.

- [x] **Step 7: Сравнение с портом**

Текущий порт (`LevelScreen`, `DoorRuntime`, рендер статиков, маски):
что рисуется сейчас для `l6_2_2`; какой пробел относительно найденного
механизма.

- [x] **Step 8: Записать research + outcome**

Обновить `docs/research/doors-visual-open-close.md`: evidence-таблицы,
ответы по каждому пункту, **Outcome A/B/C**, при A — точный scope будущей
задачи (файлы/правило/тест/визуальный гейт). Явно пометить `unverified`.

---

### Task 2: Closure — matrix/STATUS/PROJECT/D-145

**Files:**
- Modify: `docs/research/parity-matrix.md`
- Modify: `docs/STATUS.md`
- Modify: `docs/PROJECT.md`
- Modify: `docs/DECISIONS.md`

- [x] **Step 1: Применить outcome**

- **A:** P1-12c остаётся `partial`/open; добавить backlog-строку на
  реализацию open/close визуала с acceptance/проверкой.
- **B:** записать паритетное ограничение/закрытие; порт не меняется.
- **C:** записать проверенное и что нужно (live).

- [x] **Step 2: D-145**

```markdown
| D-145 | 2026-12-15 | P1-12c research: <outcome>. <door class / EF_DOOR / static / data facts>. Production code unchanged; <next task / closed>. | Evidence docs/research/doors-visual-open-close.md. |
```

- [x] **Step 3: Encoding/commit**

```powershell
foreach ($p in 'docs\research\doors-visual-open-close.md','docs\research\parity-matrix.md','docs\STATUS.md','docs\PROJECT.md','docs\DECISIONS.md') {
  $b=[IO.File]::ReadAllBytes($p); "$p nul=$((($b|?{$_ -eq 0}).Count)) bom=$($b.Length -ge 3 -and $b[0] -eq 0xEF -and $b[1] -eq 0xBB -and $b[2] -eq 0xBF)"
}
```

Commit — только по явному указанию пользователя.

---

## Self-Review (выполнено автором плана)

- **Spec coverage:** door class → Step 2; EF_DOOR → Step 3; static/anim/LVL →
  Step 4; scripts/natives → Step 5; data → Step 6; port → Step 7; outcome/docs →
  Step 8/Task 2.
- **Placeholders:** нет; outcome branches явные.
- **Risk:** `layer.jpg` содержит закрытую дверь; декомпилятор ненадёжен для
  регистровых аргументов — дизасм обязателен; live опционален.
