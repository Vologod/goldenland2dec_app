# P1-12e — cell-mask selection parity fix — plan

**Goal:** Вернуть паритет выбора/отрисовки cell-mask с `Client.dll`
`0x1202bc54`/`0x1202f17c`: right-scan `x >= person_cell_x` + per-column
selected id per subcell.

**Evidence:** `Client.dll` `0x1202bc54` (decomp line 34709:
`x >= renderer+0x9588`), `0x1202f17c` (`0x839c[sub*0x3c+col*4]`),
`docs/research/a8-mask-parity.md`.

- [x] **Step 1: Unit tests red** — `test_mask_selection.cpp`: right-boundary
  test + per-column test; `test_real_doors.cpp`: real l6_2_2 row52 col80/82.
- [x] **Step 2: Game API** — `select_cell_mask(..., person_cell_x)` condition;
  `select_column_masks(...)`; remove `select_row_mask_ids`; update
  `test_hero_wear_real.cpp`.
- [x] **Step 3: App draw** — `draw_rect_masks(person_x, person_y, ...)`:
  per-column selection; draw subcell only when id matches selected[col][sub];
  pass movement.x/hero.x from all 4 call sites.
- [x] **Step 4: Verify** — `gl_game_tests` focused 9/9; rebuild all;
  `glview_screenshot_tests` 11/11; full `ctest` 23/23 (2644.22 s) with
  `GL_GAME_DIR`; fixed render at l6_2_2 door spot vs no-masks matches
  original event selection.
- [x] **Step 5: Docs** — `a8-mask-parity.md` research note, STATUS/PROJECT/
  parity-matrix/D-147.
