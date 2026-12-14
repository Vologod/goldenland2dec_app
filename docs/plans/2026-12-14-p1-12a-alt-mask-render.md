# P1-12a alt-mask render — implementation plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Реализовать alt-mask rendering по оригиналу (closed door → alt, open → primary) и закрыть P1-12a.

**Architecture:** Assets/game: `LvlMask.flags`, `LevelMask.flags/alt_image`, alt-load, `MaskCellGrid.alt` + `rebuild_door_masks`, alt в `select_cell_mask`; App: `MaskOverlay.alt_texture`, compose, выбор в draw, обновление при `set_door_state`; тесты; closure.

**Tech Stack:** C++20, doctest, gl_assets/gl_game/gl_render/gl_app, SDL2 textures.

## Global Constraints

- Original rule: alt if runtime subcell bit `0x40000000` (closed door), primary otherwise; alt loaded when `BLK_MDSC flags&1` (110/110), file `alt/mask_<number>.csx`.
- Не писать bit `0x40000000` в `MaskSubcell.flags` (коллизия `sound<<16`); отдельный per-cell `alt`.
- `rebuild_door_masks`: zero alt, mark closed door cells (cell-level; selection uses alt only если у маски есть alt_image).
- save-restored door state — residual (P2), не расширять.
- Docs UTF-8; TDD; focused после задач, full `ctest` — closure; не пушить.

**Toolchain:**

```powershell
$tools="I:\goldenland2dec\.local\toolchains"
$env:PATH="$tools\llvm-mingw-20261006-ucrt-x86_64\bin;$tools\ninja;$tools\cmake\cmake-4.4.4-windows-x86_64\bin;$env:PATH"
$env:GL_GAME_DIR="I:\Games\Златогорье-2"
```

---

### Task 1: Data/model + runtime alt (assets/game)

**Files:**
- Modify: `src/assets/include/gl/assets/lvl.hpp`, `src/assets/src/lvl.cpp`
- Modify: `src/game/include/gl/game/level.hpp`, `src/game/include/gl/game/door_runtime.hpp`
- Modify: `src/game/src/door_runtime.cpp`, `src/game/src/level_loader.cpp`,
  `src/game/include/gl/game/mask_selection.hpp`, `src/game/src/mask_selection.cpp`
- Test: `tests/assets/test_lvl.cpp`, `tests/assets/test_level_loader.cpp`,
  `tests/game/test_door_runtime.cpp`, `tests/game/test_mask_selection.cpp`

- [ ] **Step 1: Тесты (red)**

`test_lvl.cpp` после `masks[0]/[1]` (≈:233-238) добавить:
```cpp
    CHECK(lvl.masks[0].flags == 0);
    CHECK(lvl.masks[1].flags == 99);
```

`test_door_runtime.cpp` добавить:
```cpp
TEST_CASE("door mask alt grid follows closed state") {
    gl::game::MaskCellGrid grid;
    grid.width = 4;
    grid.height = 2;
    grid.cells.resize(8);
    LevelDoor door;
    door.state = 0;
    door.cells = {{1, 1}, {2, 1}};
    const std::vector<LevelDoor> closed{door};
    gl::game::rebuild_door_masks(closed, grid);
    CHECK(grid.alt_at(1, 1));
    CHECK(grid.alt_at(2, 1));
    CHECK_FALSE(grid.alt_at(0, 0));
    door.state = 1;
    const std::vector<LevelDoor> open{door};
    gl::game::rebuild_door_masks(open, grid);
    CHECK_FALSE(grid.alt_at(1, 1));
}
```

`test_mask_selection.cpp` добавить:
```cpp
TEST_CASE("select_cell_mask reports alt for door-closed cells") {
    auto grid = make_grid(3, 3, 3, 7);
    grid.alt.assign(9, 0);
    grid.alt[1 * 3 + 1] = 1;
    auto selection = select_cell_mask(grid, 1, 1);
    for (std::size_t s = 0; s < 4; ++s) {
        CHECK(selection.applies[s] == 1);
        CHECK(selection.alt[s] == 1);
    }
}
```

`test_level_loader.cpp` добавить:
```cpp
TEST_CASE("level loader: flagged masks load alt images (l6_2_2)" *
          doctest::skip(!game_dir_available())) {
    const char *dir = std::getenv("GL_GAME_DIR");
    REQUIRE(dir != nullptr);
    auto vfs = GameVfs::mount(dir);
    REQUIRE(vfs.has_value());
    auto data = vfs->read("levels/lvl/l6_2_2.lvl");
    REQUIRE(data.has_value());
    auto lvl = parse_lvl(data.value());
    REQUIRE(lvl.has_value());
    auto level = gl::game::load_level(vfs.value(), "l6_2_2");
    REQUIRE(level.has_value());
    REQUIRE(level->masks.size() == lvl->masks.size());
    std::size_t flagged = 0;
    for (std::size_t i = 0; i < lvl->masks.size(); ++i) {
        if ((lvl->masks[i].flags & 1u) == 0) continue;
        ++flagged;
        CHECK(level->masks[i].alt_image.width > 0);
        CHECK(level->masks[i].alt_image.height > 0);
    }
    CHECK(flagged > 0);
    for (const auto &door : level->doors) {
        if (door.state != 0) continue;
        for (const auto &cell : door.cells)
            CHECK(level->mask_cells.alt_at(cell.first, cell.second));
    }
}
```

- [ ] **Step 2: Убедиться, что тесты падают**

```powershell
$env:PATH="I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin;I:\goldenland2dec\.local\toolchains\ninja;I:\goldenland2dec\.local\toolchains\cmake\cmake-4.4.4-windows-x86_64\bin;$env:PATH"
cmake --build build --target gl_assets_tests gl_game_tests gl_assets_real_tests
build\bin\gl_assets_tests.exe --test-case="*masks*"
build\bin\gl_game_tests.exe --test-case="*door mask*,*reports alt*"
```

Expected: FAIL (нет полей/функций).

- [ ] **Step 3: Assets (flags/alt_image)**

`lvl.hpp` `LvlMask`: добавить `std::uint32_t flags = 0;` (до/после number).
`lvl.cpp` `parse_masks`: `mask.flags = padding;` вместо `(void)padding;`.
`level.hpp` `LevelMask`: `std::uint32_t flags = 0;` и `gl::assets::Image alt_image;`.
`MaskCellGrid`: `std::vector<std::uint8_t> alt;` и метод:
```cpp
    bool alt_at(int x, int y) const {
        if (x < 0 || y < 0 || x >= width || y >= height) return false;
        const std::size_t index = static_cast<std::size_t>(y) * width + x;
        return index < alt.size() && alt[index] != 0;
    }
```

- [ ] **Step 4: Loader**

`level_loader.cpp`, в цикле масок: `object.flags = mask.flags;` и после
`object.image = to_image(csx.value());` — при `(mask.flags & 1u) != 0`
грузить `bitmaps/masks/alt/mask_<number>.csx` (read/decode, warn+skip при
ошибке, `object.alt_image = to_image(...)`).
После построения `mask_cells` и `doors` (перед возвратом):
```cpp
        rebuild_door_masks(level.doors, level.mask_cells);
```

- [ ] **Step 5: Runtime/selection**

`door_runtime.hpp`: объявить
```cpp
void rebuild_door_masks(std::span<const LevelDoor> doors, MaskCellGrid &grid);
```
`door_runtime.cpp` — реализация из спеки §3 (zero alt; closed doors mark cells).
`mask_selection.hpp`: `CellMaskSelection` add `std::array<std::uint8_t, 4> alt{};`.
`mask_selection.cpp`: при `right && down` — `result.alt[sub] = grid.alt_at(cell_x, cell_y) ? 1 : 0;`.

- [ ] **Step 6: Прогнать focused**

```powershell
cmake --build build --target gl_assets_tests gl_game_tests gl_assets_real_tests
build\bin\gl_assets_tests.exe
build\bin\gl_game_tests.exe
build\bin\gl_assets_real_tests.exe --test-case="*level loader*" --success
```

Expected: зелёные (l6_2_2 flagged alt загружен; rebuild/selection зелёные).

- [ ] **Step 7: Коммит**

```powershell
git add src/assets/include/gl/assets/lvl.hpp src/assets/src/lvl.cpp src/game/include/gl/game/level.hpp src/game/include/gl/game/door_runtime.hpp src/game/src/door_runtime.cpp src/game/src/level_loader.cpp src/game/include/gl/game/mask_selection.hpp src/game/src/mask_selection.cpp tests/assets/test_lvl.cpp tests/assets/test_level_loader.cpp tests/game/test_door_runtime.cpp tests/game/test_mask_selection.cpp
git commit -m "feat: load and select alt masks for closed doors (P1-12a)"
```

---

### Task 2: App render — alt texture

**Files:**
- Modify: `src/app/include/gl/app/level_screen.hpp`
- Modify: `src/app/src/level_screen.cpp`

- [ ] **Step 1: Overlay + compose**

`MaskOverlay` add `gl::render::Texture alt_texture;` (после number).
В сборке `masks_` (≈:348-362), после primary успеха:
```cpp
        MaskOverlay overlay{std::move(created.value()), mask.x, mask.y, mask.number};
        if (mask.alt_image.width > 0 && mask.alt_image.height > 0) {
            gl::assets::Image alt = compose_mask_foreground(screen.level_.background,
                                                            mask.alt_image, mask.x, mask.y);
            if (!alt.rgba.empty()) {
                auto alt_created = gl::render::Texture::from_image(renderer, alt);
                if (alt_created)
                    overlay.alt_texture = std::move(alt_created.value());
                else
                    gl::log(gl::LogLevel::warning,
                            "level '" + screen.level_.name + "': skipping alt mask " +
                                std::to_string(mask.number) + ": " +
                                alt_created.error().message);
            }
        }
        screen.masks_.push_back(std::move(overlay));
```
(заменить прежний `push_back(MaskOverlay{...})`).

- [ ] **Step 2: Draw alt**

`draw_rect_masks`, после выбора `mask` (≈:863-868):
```cpp
                const gl::render::Texture *texture = &mask->texture;
                if (level_.mask_cells.alt_at(cx, cy) && mask->alt_texture.width() > 0)
                    texture = &mask->alt_texture;
```
Заменить все `mask->texture.width()/height()` на `texture->width()/height()`
в этом блоке (source/destination).

- [ ] **Step 3: `set_door_state` обновляет alt**

`LevelScreen::set_door_state` (≈:206-220), после цикла обновления
`level_.doors`:
```cpp
    gl::game::rebuild_door_masks(level_.doors, level_.mask_cells);
```
(до `simulation_.refresh_walk_grid`).

- [ ] **Step 4: Собрать/прогнать**

```powershell
cmake --build build --target glgame glview glview_screenshot_tests glgame_screenshot_tests
build\bin\glview_screenshot_tests.exe
```

Expected: screenshot-тесты не сломаны; `glview --help` без изменений.

- [ ] **Step 5: Коммит**

```powershell
git add src/app/include/gl/app/level_screen.hpp src/app/src/level_screen.cpp
git commit -m "feat: render alt masks for closed doors (P1-12a)"
```

---

### Task 3: Closure — docs, D-143, full ctest

**Files:**
- Modify: `docs/research/parity-matrix.md`, `docs/STATUS.md`,
  `docs/PROJECT.md`, `docs/DECISIONS.md`,
  `docs/research/p1-12-alt-masks-triggers.md`

- [ ] **Step 1: Docs**

- Matrix P1-12 → `verified` (alt render implemented; refs `lvl.cpp`,
  `level_loader.cpp`, `door_runtime.cpp`, `mask_selection.cpp`,
  `level_screen.cpp`; tests); A8-5 closed.
- STATUS: close `P1-12a` (2026-12-14, D-143); section `## P1-12a — alt mask
  render (completed 2026-12-14)` with fix/tests/ctest/residual
  (save-restored door state P2; triggers P4).
- PROJECT: P1-12 closed 2026-12-14 (D-143).
- Research p1-12: add "implemented 2026-12-14 (D-143)".
- D-143: alt render per closed-door state, spawn/runtime; residual.
- Tally: P1-12 was partial, P1-12a now closed → P1-12 `verified`:
  **20 verified / 10 partial / 1 unverified / 0 contradicted / 1 superseded**.
  Update STATUS/PROJECT/DECISIONS/research; snapshots labeled.

- [ ] **Step 2: Full ctest**

```powershell
$env:PATH="I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin;$tools\ninja;$tools\cmake\cmake-4.4.4-windows-x86_64\bin;$env:PATH"
$env:GL_GAME_DIR="I:\Games\Златогорье-2"
cmake --build build
ctest --test-dir build --output-on-failure
```

Expected: 23/23; время в STATUS. Не ослаблять; при падении — BLOCKED.

- [ ] **Step 3: Encoding/commit**

```powershell
foreach ($p in 'docs/research/parity-matrix.md','docs/STATUS.md','docs/PROJECT.md','docs/DECISIONS.md','docs/research/p1-12-alt-masks-triggers.md') {
  $b=[IO.File]::ReadAllBytes($p); "$p nul=$((($b|?{$_ -eq 0}).Count)) bom=$($b.Length -ge 3 -and $b[0] -eq 0xEF -and $b[1] -eq 0xBB -and $b[2] -eq 0xBF)"
}
git add docs/research/parity-matrix.md docs/STATUS.md docs/PROJECT.md docs/DECISIONS.md docs/research/p1-12-alt-masks-triggers.md
git commit -m "docs: close P1-12a alt mask render"
```

---

## Self-Review (выполнено автором плана)

- **Spec coverage:** assets/load → Task 1 Steps 3–4; runtime/selection →
  Step 5; app render → Task 2; docs/ctest → Task 3.
- **Placeholders:** нет; real test использует `l6_2_2` (7 flagged, 42 уровня
  с flags подтверждены).
- **Type consistency:** `LvlMask.flags`/`LevelMask.flags/alt_image`,
  `MaskCellGrid.alt/alt_at`, `CellMaskSelection.alt`,
  `MaskOverlay.alt_texture` согласованы; alt cell-level + alt_image presence.
- **Risk:** save-restored doors residual; alt textures память; bit 0x40000000
  не пишется в LVL flags.
