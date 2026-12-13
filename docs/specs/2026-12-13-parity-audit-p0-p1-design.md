# Parity audit P0–P1 (assets/render) — full re-verification design

Дата: 2026-12-13. Статус: proposed (ожидает review пользователя).

Следующий срез программы полной ре-верификации после P8 (D-124). Предмет:
`parity-matrix` P0-1…P0-20 (assets/formats) и P1-1…P1-12 (level/render).
Решение: **D-138**. Production-код не меняется.

## 1. Цель

Заново подтвердить каждый P0/P1-пункт по оригинальным бинарникам и данным,
сверить с текущей реализацией/тестами порта, обновить `parity-matrix` и
сформировать приоритетный backlog. Найденные расхождения — отдельные
задачи, не правки в этом срезе.

## 2. Scope (32 строки)

**P0 — assets/formats:**

- **P0-1** PAK magic/count/FAT; **P0-2** payload `mode==0` raw / иначе zlib;
  **P0-3** дубликаты/лимиты; **P0-4** VFS precedence loose → update.N → base;
  **P0-5** casefold / `\`→`/`; **P0-6** cp1251→UTF-8.
- **P0-7** CSX заголовок/палитра/transparent; **P0-8** CSX RLE
  `0x69..0x6C`; **P0-9** CSX лимиты; **P0-10** SDB подпись/XOR `0xAA`;
  **P0-11** ITM условные блоки по типу; **P0-12** ITM неизвестный тип/хвост;
  **P0-13** BMP/PNG/JPG → RGBA.
- **P0-14** LVL 12 блоков/точный payload; **P0-15** тайлы/чанки/
  проходимость; **P0-16** LAO `(height,delay)`; **P0-17** SEF
  pack/persons/cell_groups; **P0-18** PAD заголовок/маски/crops/shadow;
  **P0-19** CSX frames по LAO; **P0-20** CS/person_script/save парсеры.

**P1 — level/render:**

- **P1-1** SEF → pack → LVL → `layer.jpg`; **P1-2** статика
  `static_<n>.csx`/порядок; **P1-3** ADSC ↔ `anim_<i>` ↔ `lao[i]`
  (сейчас `contradicted`); **P1-4** тайминг анимаций; **P1-5** порядок
  фон→статика→анимации (`superseded` A7/A8).
- **P1-6** тайлы 12×9 / чанк 24×18; **P1-7** камера clamp/pan/zoom;
  **P1-8** текстуры nearest/RGBA32/blend; **P1-9** ошибки fatal vs
  warning+skip; **P1-10** real-data sweep 175 уровней; **P1-11**
  скриншот-детерминизм/harness; **P1-12** маски (`superseded` A8).

## 3. Метод и evidence

- **Static (обязателен для форматов/рендера):** `Client.dll`, `Server.dll`,
  `GoldenLand.exe`; `llvm-objdump`/Ghidra; в отчёте — файл, SHA-256,
  ImageBase, VA/RVA, инструмент, наблюдение. Декомпил — только с
  дизасм-проверкой регистровых аргументов/структур.
- **Data (обязателен для P0):** полные sweep'ы, 0/N, не «на глаз»:
  16 PAK/FAT/payload; все непустые CSX; SDB; 1848 ITM; 1938 BMP;
  2450 PAD; 33 LAO; 261 SEF; 175 LVL; 84 `anim_*.csx`; 175 `layer.jpg`.
- **Port (обязателен):** актуальные ссылки кода/тестов; существующие
  `gl_assets_*`, `glview_screenshot_tests`, real-тесты как evidence.
- **Live (опционален):** только если статики/данных недостаточно
  (пользователь запускает игру); не обязателен. Manual visual — только
  статус `open/passed by user`, агент pass не подтверждает.
- Каждый пункт получает статус `verified/partial/unverified/missing/
  contradicted/superseded` + evidence. `verified`/`superseded` —
  лёгкая сверка текущего кода/тестов/статуса; открытые
  (`partial/unverified/contradicted`) — глубокий evidence. Новый reverse —
  только для противоречий/load-bearing; иначе `unverified`, без догадок.

## 4. Разбиение на задачи (один plan)

1. **PAK/VFS/encoding** (P0-1…P0-6): FAT/payload branch/dups/precedence/
   casefold/cp1251; SHA-256 всех `.pak`; 0/N на корпусе.
2. **CSX/SDB/ITM/images** (P0-7…P0-13): CSX header/RLE/limits/transparent
   (пиксельная сверка), SDB XOR/counts, ITM 1848, image sweep 1938 BMP.
3. **LVL/LAO/SEF/PAD/frames/CS-save** (P0-14…P0-20): 175 LVL, walk-grid,
   33 LAO, 261 SEF, 2450 PAD, 84 anim CSX, CS/person_script/save.
4. **P1 loader/static/anim** (P1-1…P1-5): path chain, static mapping/order,
   **P1-3 contradiction** (ADSC `number/name` vs `anim_<i>`/`lao[i]`;
   проверить на `l3_2/l4_1/l4_2/l89_1_a`), animation timing, draw order
   (A7/A8).
5. **P1 grid/camera/renderer/errors/real-data** (P1-6…P1-12): 24×18,
   camera clamp/pan/zoom vs original, nearest/blend/DDraw, error policy,
   175-level load sweep, screenshot determinism, masks.
6. **Closure:** report, matrix P0/P1 rewrite, STATUS backlog,
   DECISIONS D-138.

## 5. Deliverables

- `docs/research/parity-audit-p0-p1-2026-12-13.md` — таблица 32 строк:
  evidence, статус, расхождения, «что не проверено».
- `docs/research/parity-matrix.md` — P0/P1 строки перезаписаны (статусы и
  актуальные ссылки).
- `docs/STATUS.md` — раздел `P0–P1 audit backlog` с приоритетами **P0**
  (неверное поведение), **P1** (паритет кампании), **P2** (robustness/UI),
  **P3** (docs), acceptance, команда проверки, зависимости.
- `docs/DECISIONS.md` **D-138** — политика/результат ре-верификации P0–P1.
- `docs/PROJECT.md` — статус P0/P1, ссылка на аудит.

## 6. Критерии приёмки

- Каждый из 32 пунктов имеет статус и evidence (файл/SHA/RVA, data 0/N,
  test или decision); нет пунктов без источника.
- Открытые пункты проверены глубоко; `verified`/`superseded` — сверены с
  текущим кодом (статус подтверждён или понижен с причиной).
- P1-3 contradiction разрешён (verified/contradicted с точным правилом или
  backlog-задачей).
- Sweep'ы выполнены и записаны: PAK/CSX/SDB/ITM/BMP/PAD/LAO/SEF/LVL/
  anim-CSX/layer.
- Matrix/STATUS/PROJECT/D-138 обновлены; backlog приоритизирован.
- Production-код не изменён; docs UTF-8 `nul=0`/`bom=False`; manual gates —
  пользователь.

## 7. Вне scope

- Исправление расхождений (отдельные задачи по backlog).
- P2–P8, Android lifecycle.
- Полный `ctest` как гейт (production-код не меняется; focused real-тесты
  используются как evidence).
- Обязательный live-захват; live — только при необходимости.

## 8. Риски / Open Questions

- Тяжёлые sweep'ы (2450 PAD, 1938 BMP, 84 anim CSX, 175 LVL) — время;
  использовать существующие тесты/скрипты, не ослаблять гейты.
- P1 render может быть приближением (DirectDraw/камера) → `partial/
  unverified` + backlog, без догадок.
- P1-3 может потребовать нового reverse загрузчика анимаций; если не
  пиннится — `contradicted`/`unverified` с задачей, не подгонять.
- Данные игры не коммитить; отчёты — только counts/hash/пути.
