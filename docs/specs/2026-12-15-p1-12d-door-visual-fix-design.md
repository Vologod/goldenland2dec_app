# P1-12d — door visual open/close fix (design)

Дата: 2026-12-15. Статус: approved (дизайн согласован пользователем, 2026-12-15).

Реализация Outcome A из P1-12c (`docs/research/doors-visual-open-close.md`,
D-145): открытая дверь должна визуально открываться, закрытая — показывать
закрытый арт; alt-маски — по `alt_*` группе; статики — в файловом порядке
как в оригинале. Production-код меняется.

## 1. Цель

- Дверь `open` → её static скрыт (`flags` бит 1 снят), виден открытый проём
  `layer.jpg`; `closed` → static виден (`flags` бит 1 установлен).
- Начальное состояние из SEF `is_opened` (с учётом `is_inversed`).
- Alt-маски переключаются по клеткам `alt_*` группы (`BLK_DOOR` 5-я строка),
  а не `cg_*`.
- Статики рисуются в порядке `BLK_SDSC` файла (без сортировки по `number`).

## 2. Evidence

`docs/research/doors-visual-open-close.md` §3; `Client.dll` SHA-256
`FBF213B4…5C16`:
- `0x12038d38`: open → `FUN_1202b4b0(...,0)` по `alt_*` + `static_flags &= ~2`;
  closed → `FUN_1202b4b0(...,1)` + `|=2`.
- `0x1202d53c`: статик рисуется при `(flags&1)&&(flags&2)`; `flags =
  param1 | param2<<16`; порядок — файловый.
- `0x12038d94`: эффективное состояние `state ^ is_inversed`.

## 3. Assets

`LvlDoor` (`src/assets/include/gl/assets/lvl.hpp`):
`name`, `open_trigger`, `close_trigger`, `cell_group`, `alt_group`,
`static_name` — все 6 строк `BLK_DOOR` сохраняются (`parse_doors`).

## 4. Game

`LevelStatic`: `name`, `flags` (`param1 | param2<<16`), `number`, `x`, `y`,
`image`; видимость вычисляется как `(flags&1)&&(flags&2)`.

`LevelDoor`: `name`, `state`, `cells` (cg), `alt_cells`, `static_name`,
`inverted`; helper `bool visual_open() const { return (state != 0) ^ inverted; }`.

`resolve_level_door`: резолвит LVL door по имени, cg-группу по `cell_group`,
alt-группу по `alt_group` (missing → warn + пустые `alt_cells`, дверь
валидна), `static_name`, `inverted = sef.is_inversed != 0`. `state` остаётся
raw (`is_opened`) для walk grid.

`rebuild_door_masks`: для каждой двери с `!visual_open()` ставит `grid.alt`
для клеток `alt_cells` (`tile/2`), затем очищает массив; `cg` не используется.

`level_loader`: `LevelStatic` заполняется из `lvl->statics` в файловом
порядке (без `stable_sort`) с `name/flags`; после статиков и масок
применяется начальное состояние SEF-дверей: `flags` бит 1 по
`visual_open()`. LVL-only двери (нет SEF) не применяются.

## 5. App

`LevelScreen::Sprite` хранит `level_index` (индекс в `level_.statics`), `x`,
`y`, `texture`; рендер статиков рисует только
`(flags&1)&&(flags&2)`. `set_door_state`: после `doors_.set` и обновления
`level_.doors` находит static по `static_name`, выставляет/снимает бит 1 по
`visual_open()`, пересобирает alt-grid (`rebuild_door_masks`). Debug overlay
не меняется (рисует все статики).

## 6. Ошибки/robustness

- Нет LVL door для SEF имени → warning + skip (как сейчас).
- Нет cg-группы → skip (как сейчас). Нет alt-группы → warning + пустые
  `alt_cells` (alt-маски не переключаются), дверь остаётся.
- Нет static с `static_name` → warning при применении визуала (no-op).
- Дубли имён static: обновляются все совпавшие (оригинал ищет по map-индексу;
  в retail дублей нет).

## 7. Тесты

- `tests/assets/test_lvl.cpp`: `LvlDoor` все 6 полей.
- `tests/assets/test_level_loader.cpp`: l6_2_2 статики в файловом порядке
  (`0,1,4,5,3,6,2`), `name/flags`; открытые `door_to_holl`/`door_lamp_room`/
  `door_cand_room` → их static `flags&2 == 0`, закрытые → `flags&2 != 0`;
  alt-cells закрытых дверей = `alt_*` (`alt_to_holl` 133; не `cg_to_holl`);
  l1_1 порядок/координаты сохраняются.
- `tests/game/test_door_runtime.cpp`: synthetic `alt_cells` (не `cells`);
  `visual_open` с `inverted`; resolution alt cells/static name/inverted.
- `tests/game/test_real_doors.cpp` (real): `l6_2_2` open/closed static
  visibility и alt-cells; `l10_1`/`l10_1_2` walkable без изменений.
- Полный `ctest` с `GL_GAME_DIR`; `glview_screenshot` (если затронут) —
  зелёный. Visual gate `l6_2_2` — пользователь.

## 8. Non-goals

- Hover-подсветка триггерным силуэтом (`EF_DOOR` pass7 `0x1202e1fc` +
  `0x12039244`) — P4/EF_DOOR residual.
- Звук `door_open.ssh`/`door_close.ssh` — P8.
- Server→client sync `entity+0x24` — unverified; порт использует
  `RS_SetDoorState`/`set_door_state`.
- `l9_2_1` LVL-only `door_closet` (`__NOT_DEFINED__`).

## 9. Acceptance

- `l6_2_2`: `door_to_holl`/`door_lamp_room`/`door_cand_room` открыты →
  статики скрыты; остальные двери закрыты → статики видны; `set_door_state`
  переключает визуал.
- Alt-маски закрытых дверей используют `alt_*` группы (корпус 0/N
  расхождений по разрешению; `l6_2_2` alt_to_holl=133).
- Статики в файловом порядке; `gl_assets`/`gl_game`/`ctest` зелёные.
- STATUS/PROJECT/parity-matrix/DECISIONS обновлены; docs UTF-8 no BOM.
