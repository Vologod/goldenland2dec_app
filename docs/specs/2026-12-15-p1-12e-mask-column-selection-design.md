# P1-12e — cell-mask selection parity fix (design)

Дата: 2026-12-15. Статус: approved (bugfix по репорту пользователя).

Симптом: на `l6_2_2` (комната `door_cand_room` / маска 72, `static_3`)
персонаж в проёме/рядом с косяком частично скрыт косяком; должен быть
виден поверх (user, 2026-12-15). Расследование: `A8` mask selection в порте
не совпадает с `Client.dll` `0x1202bc54`/`0x1202f17c`.

## Причина (root cause)

1. `select_cell_mask` (`src/game/src/mask_selection.cpp`) в право-скане не
   проверяет условие оригинала `x >= renderer+0x9588` (`person big cell x`,
   `0x1202bc54` @ `0x1202bc..` / decomp line 34709; документировано в
   `docs/research/a8-mask-parity.md` §«Grid renderer+0x8344», но в коде
   отсутствовало). Из-за этого маска выбирается по `flags&2` левее клетки
   персонажа.
2. `LevelScreen::draw_rect_masks` собирал **общий набор** id по строке кадра и
   рисовал маску в любой клетке кадра с этим id. Оригинал хранит выбранный id
   **по колонке кадра и subcell**: `ApplyCellMask(cell_x, cell_y, column)`
   пишет `id` в `renderer+0x839c[sub*0x3c + column*4]`, а `0x1202f17c`
   (`param_4=1`) рисует subcell только если `grid.mask == selected[col][sub]`
   и `applies[sub]`. Общий набор рисовал косяк/стену в колонках, где
   оригинал маску не выбирал (напр. `l6_2_2` row 52: id 60/mask 72
   выбран только с колонки x82, порт рисовал его в x80/x81).

## Fix

- `mask_selection.hpp/.cpp`: `select_cell_mask(grid, cell_x, cell_y,
  person_cell_x)` с условием `x >= person_cell_x` в right-скане;
  `select_column_masks(grid, cell_x0, cell_x1, cell_y, person_cell_x)` —
  per-column `CellMaskSelection` (удалён `select_row_mask_ids`).
- `level_screen.hpp/.cpp`: `draw_rect_masks(renderer, person_x, person_y,
  world_x, world_y, world_w, world_h)`; для каждой клетки кадра `column =
  cx - cell_x0`, subcell рисуется только при `selection.applies[sub] &&
  cell.mask == selection.mask_index[sub]` (dedupe того же id в клетке).
  Вызовы: NPC body/shadow — `movement.x/movement.y`; hero body/shadow —
  `hero.x/hero.y`.
- Тесты: unit (`test_mask_selection.cpp`) — right-граница по person_cell_x,
  per-column selections; real `test_real_doors.cpp` — `l6_2_2` row52:
  колонка 80 не выбирает mask id 60, колонка 82 выбирает; `l6_2_2` реальный
  кейс. `test_hero_wear_real.cpp` обновлён под новую сигнатуру.

## Acceptance

- На `l6_2_2` персонаж в `door_cand_room`/рядом с косяком (tile ~(162,105),
  (163,104)) виден поверх косяка согласно оригиналу (fixed-рендер совпадает
  с original-событиями масок; visual gate user).
- `gl_game_tests` зелёный; `glview_screenshot_tests` зелёный; полный
  `ctest` с `GL_GAME_DIR` зелёный.
- Docs/STATUS/PROJECT/matrix/D-147 обновлены; UTF-8 no BOM.
