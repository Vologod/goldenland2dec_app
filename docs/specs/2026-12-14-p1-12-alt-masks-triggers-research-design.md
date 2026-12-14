# P1-12 — alt masks / triggers research design

Дата: 2026-12-14. Статус: approved (пользователь, 2026-12-14).

Research-гейт P1-12 из P0–P1 parity audit (D-138): alt-маски
(`bitmaps/masks/alt/mask_*.csx`, 157) и trigger-CSX (2018) не
загружаются/не рисуются портом. Прежде чем менять код — выяснить, что из
этого вообще используется в игровом рендере оригинала.

## 1. Цель

Статически (и, при необходимости, read-only live/console) определить:
- где и при каких условиях оригинал использует **alt-маску** (загрузчик
  грузит её при `mask.flags & 1`, `Client.dll` `0x1202acb5`);
- рисует ли **Client** `trigger_*.csx` (или это EF_TRIGGER/P4 и/или
  host/editor-путь `GoldenLand.exe` `0x484a80`);
- outcome A/B/C и точный scope будущей реализации.

Production-код в этом срезе не меняется.

## 2. Scope

Входит:

- Разбор `BLK_MDSC` entry (16 B: `flags,number,x,y`; порт `LvlMask`
  теряет `flags`).
- Alt-загрузчик `0x1202aca6..0x1202ad9e`: куда сохраняется alt-текстура
  (mask element stride `0xC8`, поле), при каком `r_masks_mode`/
  `r_masked_show`/`r_masks_show` (defaults 0) она читается.
- Рендер масок `0x1202bc54` (`ApplyCellMask`), `0x1202cf9a`/`0x1202f693`
  (mode 0/1/2), `0x1202e370`/`0x1202f17c` (A8/D-037) — есть ли ветка alt.
- Trigger-спрайты: BLK_TDSC описания, path `trigger_%d`, кто грузит
  (host/Client), рисует ли Client (EF_TRIGGER) или editor/debug.
- Точный список evidence (RVA/инструкции/live-ключи); неподтверждённое —
  `unverified`, без догадок.

Не входит:

- Реализация alt-рендера/триггеров (отдельная задача по outcome).
- P4 EF_TRIGGER entity render (если окажется P4-scope).
- Изменение A8/D-037 normal masks.

## 3. Метод

- Static: `llvm-objdump -d` (Client.dll/Server.dll/GoldenLand.exe),
  `llvm-strings`, PE section→VA mapping; декомпилятор только с
  дизасм-проверкой.
- Data: counts 157 alt / 2018 trigger; flags распределение по `BLK_MDSC`
  на всех 175 LVL (сколько `flags&1`).
- Live (опционально): read-only консольные значения `r_masks_mode`/
  `r_masked_show`/`r_masks_show` (defaults 0), если пользователь запустит
  игру; агент pass не подтверждает.
- Comparison: текущий порт (`level_loader.cpp`, `mask_selection.cpp`,
  `level_screen.cpp`, `trigger_runtime.cpp`).

## 4. Outcomes

- **A. Alt-маски используются в игровом рендере (не только debug):**
  зафиксировать точное правило (флаг/режим/слой) и завести отдельную
  задачу на реализацию (загрузка+рендер+тест). P1-12 остаётся partial.
- **B. Alt-маски — debug/console-only, triggers — не Client-рендер (P4/
  editor):** P1-12 закрывается как «нет игрового паритетного пробела» с
  evidence; порт не меняется; residual/backlog (P4 EF_TRIGGER) в STATUS.
- **C. Не пиннится:** P1-12 partial, записать проверенное; при
  необходимости — live-гейт пользователя.

## 5. Deliverables

- `docs/research/p1-12-alt-masks-triggers.md` (evidence + outcome).
- `docs/research/parity-matrix.md` P1-12 (статус по outcome), A8-5 ссылка.
- `docs/STATUS.md` (outcome/backlog), `docs/PROJECT.md` при необходимости.
- `docs/DECISIONS.md` **D-142** (outcome-политика).
- Spec/plan.

## 6. Критерии приёмки

- Каждый вопрос (alt usage, trigger render) имеет ответ + evidence
  (RVA/инструкции/data/live) или `unverified` с поиском.
- `BLK_MDSC` flags распределение по 175 LVL записано (0/N).
- Outcome A/B/C; при A — отдельная задача; при B — P1-12 closed.
- Matrix/STATUS/D-142 обновлены; production-код не изменён; docs UTF-8.

## 7. Риски

- Alt-рендер может зависеть от debug-режимов → легко принять debug за
  игровой; проверять defaults (`r_masks_* = 0`) и live, если доступно.
- Trigger-спрайты могут быть EF_TRIGGER (P4) — не расширять P1.
- Декомпилятор ненадёжен для регистровых аргументов/склейки — дизасм
  обязателен.
- Host/Client разделение: `trigger_%d` путь в `GoldenLand.exe` не значит
  Client-рендер.
