# P1-12a — alt mask render design

Дата: 2026-12-14. Статус: approved (пользователь, 2026-12-14).

Закрытие `P1-12a` (backlog из P1-12 research, D-142). Research:
`docs/research/p1-12-alt-masks-triggers.md`. Решение: **D-143**.

## 1. Цель

Воспроизвести оригинальный alt-mask рендер: маска из `bitmaps/masks/alt/mask_<n>.csx`
используется для subcells закрытой двери (runtime bit `0x40000000`), primary —
для открытой; при `BLK_MDSC flags&1` (110 масок/42 уровня, 110/110 alt
есть). Загрузка alt сейчас отсутствует; порт рисует только primary.

## 2. Scope

Входит:

- `LvlMask.flags` (первый u32 BLK_MDSC entry, сейчас `padding` отбрасывается).
- `LevelMask.flags`, `LevelMask.alt_image` (empty, если нет/не flagged).
- Loader: primary как сейчас; при `flags&1` грузить
  `bitmaps/masks/alt/mask_<number>.csx` в `alt_image` (fout → warn, primary остаётся).
- `MaskCellGrid.alt` (per-cell `uint8_t`) + `rebuild_door_masks(doors, grid)`:
  closed (`state==0`) → alt на клетках cell-group; open → primary. Вызов
  при загрузке (spawn state) и в `LevelScreen::set_door_state`.
- `CellMaskSelection.alt[4]` (per-subcell) в `select_cell_mask`.
- App: `MaskOverlay.alt_texture` (composed alt foreground), draw выбирает alt
  texture, если клетка alt и alt есть.
- Тесты: parse flags; rebuild/selection; real level с flagged-closed дверью;
  screenshot/visual gate (пользователь).

Не входит:

- Save-restored door state (P2, если не реализован) — residual в docs.
- Trigger-спрайты (P4).
- Изменение normal mask rule A8/D-037.

## 3. Модель

**Load (`level_loader.cpp`):**
- после primary mask (если `mask.flags & 1`):
```cpp
        if ((mask.flags & 1u) != 0) {
            const std::string alt_path = pack_path(
                level.pack, "bitmaps/masks/alt/mask_" + std::to_string(mask.number) + ".csx");
            auto alt_data = vfs.read(alt_path);
            if (!alt_data) {
                warn("level '" + level.name + "': " +
                     contextual(alt_data.error(), "skipping alt mask", alt_path).message);
            } else {
                auto alt_csx = decode_csx(alt_data.value());
                if (!alt_csx) {
                    warn("level '" + level.name + "': " +
                         contextual(alt_csx.error(), "skipping alt mask", alt_path).message);
                } else {
                    object.alt_image = to_image(alt_csx.value());
                }
            }
        }
```
- `LvlMask.flags = padding;` (parse_masks), `LevelMask.flags = mask.flags;`.
- После построения `mask_cells` и `level.doors`: `level.mask_cells.alt.assign(width*height, 0);
  rebuild_door_masks(level.doors, level.mask_cells);`.

**Runtime (`door_runtime.cpp`):**
```cpp
void rebuild_door_masks(std::span<const LevelDoor> doors, MaskCellGrid& grid) {
    if (grid.width <= 0 || grid.height <= 0) return;
    grid.alt.assign(static_cast<std::size_t>(grid.width) * grid.height, 0);
    for (const LevelDoor& door : doors) {
        if (door.state != 0) continue;
        for (const auto& cell : door.cells) {
            if (cell.first < 0 || cell.second < 0) continue;
            const int x = cell.first / 2;
            const int y = cell.second / 2;
            if (x >= grid.width || y >= grid.height) continue;
            grid.alt[static_cast<std::size_t>(y) * grid.width + x] = 1;
        }
    }
}
```
`LevelScreen::set_door_state`: после обновления `level_.doors` —
`rebuild_door_masks(level_.doors, level_.mask_cells);`.

**Selection (`mask_selection.cpp`):** `CellMaskSelection` add
`std::array<std::uint8_t,4> alt{};`; при `applies[sub]`:
`result.alt[sub] = grid.alt_at(cell_x, cell_y) ? 1 : 0;`.

**App (`level_screen.cpp`):**
- `MaskOverlay` add `gl::render::Texture alt_texture;`.
- При сборке overlay: если `mask.alt_image.width/height > 0`,
  `alt_texture = create(compose_mask_foreground(background, mask.alt_image, mask.x, mask.y))`.
- `draw_rect_masks`: после выбора `mask`:
```cpp
                const gl::render::Texture* texture = &mask->texture;
                if (level_.mask_cells.alt_at(cx, cy) && mask->alt_texture.width() > 0)
                    texture = &mask->alt_texture;
```
и далее использовать `texture->width()/height()`/рисование.

## 4. Тесты

- `test_lvl.cpp`: BLK_MDSC entry flags парсятся (`padding`→`flags`), напр.
  synthetic payload count=1, flags=1.
- `test_masks`/`test_mask_selection`: `rebuild_door_masks`:
  synthetic grid 2×2, closed door cell → alt=1; open → 0; несколько дверей.
  `select_cell_mask` возвращает `alt=1` для alt-клетки.
- `test_level_loader.cpp` (real): уровень с flagged маской и закрытой дверью
  (найти из данных, у него `flags&1` + alt-файл; кандидат `l1_1`/др.).
  Проверить: у flagged `LevelMask.alt_image` непустой; alt-клетка двери=1;
  после `rebuild_door_masks` с открытой дверью — 0.
- Screenshot/visual: `glview --draw-masks` (или `--masks`) на уровне с
  закрытой дверью — alt виден; manual gate пользователь.

## 5. Deliverables

- `src/assets/include/gl/assets/lvl.hpp`, `src/assets/src/lvl.cpp`,
  `src/game/include/gl/game/{level,door_runtime,mask_selection}.hpp`,
  `src/game/src/{level_loader,door_runtime,mask_selection}.cpp`,
  `src/app/include/gl/app/level_screen.hpp`, `src/app/src/level_screen.cpp`.
- Tests: `tests/assets/test_lvl.cpp`, `tests/assets/test_level_loader.cpp`,
  `tests/game/test_mask_selection.cpp` (+test_main already).
- `docs/research/parity-matrix.md` P1-12 verified, A8-5 closed; `docs/STATUS.md`
  close P1-12a; `docs/PROJECT.md`; `docs/DECISIONS.md` **D-143**.
- Spec/plan.

## 6. Критерии приёмки

- `LvlMask.flags`/`LevelMask.flags`/`alt_image`; 110/110 flagged грузят alt
  (real level/выборка).
- Closed door → alt клетки/выбор alt texture; open → primary; `set_door_state`
  обновляет.
- Unit/real тесты зелёные; screenshot на closed-door уровне; manual visual
  gate — пользователь.
- Full `ctest` с `GL_GAME_DIR` зелёный.
- Matrix P1-12 verified; STATUS closed P1-12a; D-143; docs UTF-8.

## 7. Риски

- Save-restored door state: если порт не восстанавливает двери из save —
  alt после загрузки save будет spawn-состоянием; residual/backlog P2.
- Overlap door cell groups — `rebuild` берёт объединение closed (last-wins
  по state), соответствует «любая закрытая дверь = alt».
- Alt-текстуры 157 файлов, но грузятся только 110 flagged; память +1
  foreground на уровень.
- `0x40000000` не пишем в `MaskSubcell.flags` (избегаем коллизии с
  `sound<<16`) — используем отдельный `alt` массив.
