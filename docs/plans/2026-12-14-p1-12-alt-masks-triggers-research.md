# P1-12 alt masks / triggers — research plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Статически/данными определить, используются ли alt-маски в игровом рендере и рисует ли Client trigger-CSX; outcome A/B/C и документы.

**Architecture:** Один research-отчёт `docs/research/p1-12-alt-masks-triggers.md`; разбор загрузчика/рендера масок (`Client.dll`), BLK_MDSC flags sweep по 175 LVL, trigger-путь host/Client; затем docs/closure.

**Tech Stack:** llvm-objdump/strings, GameVfs/parse_lvl, temp-harness (не коммитится).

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

### Task 1: Research — alt mask render usage + trigger sprites

**Files:**
- Create: `docs/research/p1-12-alt-masks-triggers.md`

- [ ] **Step 1: BLK_MDSC flags sweep (175 LVL)**

`BLK_MDSC` payload = `u32 count` + `count × 16 B (flags, number, x, y)`.
Собрать временный harness (вне репозитория, `%TEMP%`), который читает все
`levels/lvl/*.lvl` через `GameVfs`, находит ASCII `BLK_MDSC`, читает
`size` (LE u32) и payload, считает: total entries, `flags&1`, sentinel
`number==0xFFFFFFFF`. Записать counts (0/N). Не коммитить harness.

- [ ] **Step 2: Alt-загрузчик — куда сохраняется**

Дизасм `Client.dll`:

```powershell
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x1202ac70 --stop-address=0x1202ada0 "$env:GL_GAME_DIR\Client.dll"
```

Определить: stride `0xC8`, поле alt-текстуры в mask element, роль вызова
`0x12015c04` (load), условие `flags&1` (+ `number==-1` skip). Записать
инструкции/смещения.

- [ ] **Step 3: Где alt читается в рендере**

Искать читателей поля alt-текстуры и режимы:

```powershell
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x1202bc54 --stop-address=0x1202bd50 "$env:GL_GAME_DIR\Client.dll"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x1202cf40 --stop-address=0x1202d0f0 "$env:GL_GAME_DIR\Client.dll"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x1202f640 --stop-address=0x1202f800 "$env:GL_GAME_DIR\Client.dll"
& $od -d --x86-asm-syntax=intel --no-show-raw-insn --start-address=0x1202e300 --stop-address=0x1202e420 "$env:GL_GAME_DIR\Client.dll"
```

`r_masks_show=0x12106bfc`, `r_masks_mode=0x12106bf8`, `r_masked_show=0x12106bec`
(registration `0x12002400..0x12002490`, defaults 0). Ответить: alt-маска
используется при default mode 0 (игровой рендер) или только в
`r_masks_mode` 1/2 / `r_masked_show` (debug)? Точные ветки/условия.

- [ ] **Step 4: Trigger-CSX — кто грузит/рисует**

```powershell
& $st -t x "$env:GL_GAME_DIR\GoldenLand.exe" 2>$null | Select-String -Pattern "triggers"
& $st -t x "$env:GL_GAME_DIR\Client.dll" 2>$null | Select-String -Pattern "trigger_"
```

Проверить: путь `trigger_%d` только в host; Client импорт/вызовов нет?
EF_TRIGGER (тип 16?) рисуется ли Client (спрайтовый путь) или host/editor.
Связать с D-036 (EF_TRIGGER не реализован в порте) и P4. Ответить: P1 или
P4/editor.

- [ ] **Step 5: Записать research + outcome**

`docs/research/p1-12-alt-masks-triggers.md`: таблицы evidence, flags
counts, alt usage verdict, trigger verdict, **Outcome A/B/C** и точный
scope будущей задачи (если A). Явно пометить unverified.

- [ ] **Step 6: Коммит**

```powershell
git add docs/research/p1-12-alt-masks-triggers.md
git commit -m "docs: research P1-12 alt masks and trigger sprites"
```

---

### Task 2: Closure — matrix/STATUS/D-142

**Files:**
- Modify: `docs/research/parity-matrix.md`
- Modify: `docs/STATUS.md`
- Modify: `docs/PROJECT.md`
- Modify: `docs/DECISIONS.md`

- [ ] **Step 1: Применить outcome**

- **A:** P1-12 остаётся `partial`; добавить backlog-строку на реализацию
  alt-рендера с acceptance/проверкой.
- **B:** P1-12 → `verified` (игрового пробела нет: alt — debug/console
  only, triggers — P4/editor); A8-5 обновить; backlog `P4 EF_TRIGGER`.
- **C:** P1-12 `partial`, записать проверенное и что нужно (live).

- [ ] **Step 2: D-142**

```markdown
| D-142 | 2026-12-14 | P1-12 research: <outcome>. <alt-mask usage facts; trigger facts>. Production code unchanged; <P1-12 closed / backlog task>. | Evidence docs/research/p1-12-alt-masks-triggers.md. |
```

- [ ] **Step 3: Encoding/commit**

```powershell
foreach ($p in 'docs\research\p1-12-alt-masks-triggers.md','docs\research\parity-matrix.md','docs\STATUS.md','docs\PROJECT.md','docs\DECISIONS.md') {
  $b=[IO.File]::ReadAllBytes($p); "$p nul=$((($b|?{$_ -eq 0}).Count)) bom=$($b.Length -ge 3 -and $b[0] -eq 0xEF -and $b[1] -eq 0xBB -and $b[2] -eq 0xBF)"
}
git add docs/research/p1-12-alt-masks-triggers.md docs/research/parity-matrix.md docs/STATUS.md docs/PROJECT.md docs/DECISIONS.md
git commit -m "docs: close P1-12 alt-mask/trigger research"
```

---

## Self-Review (выполнено автором плана)

- **Spec coverage:** alt loader/render → Steps 2–3; triggers → Step 4;
  data sweep → Step 1; outcome/docs → Steps 5–6/Task 2.
- **Placeholders:** нет; outcome branches явные.
- **Risk:** alt debug vs gameplay — проверять defaults/live; trigger host vs
  Client — разделять.
