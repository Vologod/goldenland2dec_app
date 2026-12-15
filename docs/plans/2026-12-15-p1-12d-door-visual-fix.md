# P1-12d — door visual open/close fix — implementation plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Дверь визуально открывается/закрывается: closed → static виден, open → скрыт; alt-маски переключаются по `alt_*` группе; статики в файловом порядке.

**Architecture:** Данные LVL/SEF расширяются (`LvlDoor` 6 строк, `LevelStatic` `name/flags`, `LevelDoor` `alt_cells/static_name/inverted`); SDL-free helpers в `gl::game` (`apply_door_static`, `rebuild_door_masks` по alt-cells); loader применяет начальное состояние; `LevelScreen` рисует только видимые статики и переключает их в `set_door_state`.

**Tech Stack:** C++20, CMake/Ninja, doctest, `gl_assets`/`gl_game`, `glview`/`glgame`; реальные данные `GL_GAME_DIR`.

## Global Constraints

- Оригинал — источник истины; evidence `docs/research/doors-visual-open-close.md` (D-145).
- TDD: сначала падающий тест, затем минимальная реализация.
- Слои только вниз; `assets` без SDL; `game` SDL-free.
- Не коммитить данные игры/временные harnesses; docs UTF-8 no BOM.
- Не коммитить/пушить без явной просьбы пользователя.
- Полный `ctest` с `GL_GAME_DIR` на финальном дереве.

**Toolchain:**

```powershell
$tools="I:\goldenland2dec\.local\toolchains"
$env:PATH="$tools\llvm-mingw-20261006-ucrt-x86_64\bin;$tools\ninja;$tools\cmake\cmake-4.4.4-windows-x86_64\bin;$env:PATH"
$env:GL_GAME_DIR="I:\Games\Златогорье-2"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
```

---

### Task 1: Assets — сохранить 6 полей `LvlDoor`

**Files:**
- Modify: `src/assets/include/gl/assets/lvl.hpp` (`LvlDoor`)
- Modify: `src/assets/src/lvl.cpp` (`parse_doors`, ~195-217)
- Test: `tests/assets/test_lvl.cpp` (`LVL: parses all 12 blocks`, ~265-269)

**Interfaces:**
- Produces: `LvlDoor{name, open_trigger, close_trigger, cell_group, alt_group, static_name}`.

- [x] **Step 1: Write failing assertions**

In `tests/assets/test_lvl.cpp` in `TEST_CASE("LVL: parses all 12 blocks")` replace the door checks with:

```cpp
    REQUIRE(lvl.doors.size() == 2);
    CHECK(lvl.doors[0].name == "door_a");
    CHECK(lvl.doors[0].open_trigger == "open_a");
    CHECK(lvl.doors[0].close_trigger == "close_a");
    CHECK(lvl.doors[0].cell_group == "grp_a");
    CHECK(lvl.doors[0].alt_group == "default");
    CHECK(lvl.doors[0].static_name == "static_a");
    CHECK(lvl.doors[1].name == "door_b");
    CHECK(lvl.doors[1].cell_group == "grp_b");
```

- [x] **Step 2: Run test to verify failure**

```powershell
cmake --build build --target gl_assets_tests
build\bin\gl_assets_tests.exe --test-case="LVL: parses all 12 blocks"
```

Expected: compile error (`LvlDoor` has no `open_trigger`/`alt_group`/`static_name`).

- [x] **Step 3: Implement**

`src/assets/include/gl/assets/lvl.hpp`:

```cpp
struct LvlDoor {
    std::string name;
    std::string open_trigger;
    std::string close_trigger;
    std::string cell_group;
    std::string alt_group;
    std::string static_name;
};
```

`src/assets/src/lvl.cpp` `parse_doors` loop (`fields` order is the 6 file strings):

```cpp
        doors.push_back(LvlDoor{std::move(fields[0]), std::move(fields[1]),
                                std::move(fields[2]), std::move(fields[3]),
                                std::move(fields[4]), std::move(fields[5])});
```

- [x] **Step 4: Run test to pass**

```powershell
cmake --build build --target gl_assets_tests
build\bin\gl_assets_tests.exe --test-case="LVL: parses all 12 blocks"
```

Expected: PASS.

---

### Task 2: Game — flags/name, alt cells, visual state, loader order/initial apply

**Files:**
- Modify: `src/game/include/gl/game/level.hpp`
- Modify: `src/game/include/gl/game/door_runtime.hpp`
- Modify: `src/game/src/door_runtime.cpp`
- Modify: `src/game/src/level_loader.cpp` (~100-110, ~201-228)
- Test: `tests/game/test_door_runtime.cpp` (~62-112)
- Test: `tests/assets/test_level_loader.cpp` (~100-122, ~145-149)

**Interfaces:**
- `LevelStatic{number,x,y,image,name,flags}`.
- `LevelDoor{name,state,cells,alt_cells,static_name,inverted; bool visual_open() const}`.
- `bool apply_door_static(const LevelDoor&, std::span<LevelStatic>)` — bit1 = `!visual_open()`, returns false if no static by `static_name`.
- `void rebuild_door_masks(std::span<const LevelDoor>, MaskCellGrid&)` — `grid.alt` from `alt_cells`, closed = `!visual_open()`.
- `resolve_level_door(...)` fills `alt_cells`/`static_name`/`inverted`; missing cg → no value; missing alt group → empty `alt_cells`.

- [x] **Step 1: Write failing game tests**

In `tests/game/test_door_runtime.cpp`:

```cpp
TEST_CASE("door visual state toggles the static visibility flag") {
    gl::game::LevelStatic a;
    a.name = "static_a";
    a.flags = 0x00020001u;
    gl::game::LevelStatic b;
    b.name = "static_b";
    b.flags = 0x00020003u;
    std::vector<gl::game::LevelStatic> statics{a, b};

    LevelDoor door;
    door.name = "door_a";
    door.static_name = "static_a";
    door.state = 0;
    CHECK(gl::game::apply_door_static(door, statics));
    CHECK((statics[0].flags & 2u) != 0);
    CHECK((statics[1].flags & 2u) != 0);

    door.state = 1;
    CHECK(gl::game::apply_door_static(door, statics));
    CHECK((statics[0].flags & 2u) == 0);
    CHECK((statics[1].flags & 2u) != 0);

    door.inverted = true;
    CHECK(gl::game::apply_door_static(door, statics));
    CHECK((statics[0].flags & 2u) != 0);

    door.static_name = "missing";
    CHECK_FALSE(gl::game::apply_door_static(door, statics));
}

TEST_CASE("door mask alt grid follows closed alt cells") {
    gl::game::MaskCellGrid grid;
    grid.width = 4;
    grid.height = 2;
    grid.cells.resize(8);
    LevelDoor door;
    door.state = 0;
    door.cells = {{2, 2}};
    door.alt_cells = {{2, 2}, {4, 2}};
    std::vector<LevelDoor> doors{door};
    gl::game::rebuild_door_masks(doors, grid);
    CHECK(grid.alt_at(1, 1));
    CHECK(grid.alt_at(2, 1));
    CHECK_FALSE(grid.alt_at(0, 0));
    door.state = 1;
    doors[0] = door;
    gl::game::rebuild_door_masks(doors, grid);
    CHECK_FALSE(grid.alt_at(1, 1));
    CHECK_FALSE(grid.alt_at(2, 1));
}
```

Update `TEST_CASE("level door resolution requires an exact lvl record and cell group")`:
prepare `lvl.open_trigger="open"`, `lvl.close_trigger="close"`, `lvl.alt_group="alt_a"`, `lvl.static_name="static_a"`, `sef.is_inversed=1`; add alt group `alt_a` cells `{{5,6}}`; assert `resolved->alt_cells` = `{{5,6}}`, `resolved->static_name=="static_a"`, `resolved->inverted`, `resolved->visual_open()==false` for `state=1`.

- [x] **Step 2: Write failing loader tests**

`tests/assets/test_level_loader.cpp`, replace `TEST_CASE("level loader: statics are loaded in number order")` with file order:

```cpp
TEST_CASE("level loader: statics keep file order and flags") {
    // ... mount/load l6_2_2 ...
    const std::array<std::pair<int,int>,7> expected = {{{762,1000},{1112,1215},
        {1853,480},{2203,677},{1878,800},{1098,964},{1517,596}}};
    const std::array<std::string,7> names = {"L6_2_2_static_0","L6_2_2_static_1",
        "L6_2_2_static_4","L6_2_2_static_5","L6_2_2_static_3",
        "L6_2_2_static_6","L6_2_2_static_2"};
    REQUIRE(level->statics.size() == expected.size());
    for (std::size_t i = 0; i < expected.size(); ++i) {
        CHECK(level->statics[i].x == expected[i].first);
        CHECK(level->statics[i].y == expected[i].second);
        CHECK(level->statics[i].name == names[i]);
        CHECK(level->statics[i].flags == 0x00020001u);
    }
```

In `TEST_CASE("level loader: flagged masks load alt images (l6_2_2)")`, replace the closed-door loop:

```cpp
    for (const auto &door : level->doors) {
        REQUIRE(door.alt_cells.size() >= door.cells.size());
        for (const auto &cell : door.alt_cells)
            CHECK(level->mask_cells.alt_at(cell.first / 2, cell.second / 2));
    }
```

Add a new test:

```cpp
TEST_CASE("level loader: door visual state follows SEF is_opened (l6_2_2)") {
    // mount/load l6_2_2
    auto find_static = [&](std::string_view name) -> const gl::game::LevelStatic* {
        for (const auto &s : level->statics) if (s.name == name) return &s;
        return nullptr;
    };
    for (const auto &door : level->doors) {
        const auto *s = find_static(door.static_name);
        REQUIRE(s != nullptr);
        CHECK(((s->flags & 2u) != 0) == !door.visual_open());
    }
    const auto *open = find_static("L6_2_2_static_1"); // door_to_holl open
    REQUIRE(open != nullptr);
    CHECK((open->flags & 2u) == 0);
    const auto *closed = find_static("L6_2_2_static_4"); // door_corn_room closed
    REQUIRE(closed != nullptr);
    CHECK((closed->flags & 2u) != 0);
    const auto &alt = *std::find_if(level->doors.begin(), level->doors.end(),
        [](const auto &d){ return d.name == "door_to_holl"; });
    CHECK(alt.alt_cells.size() == 133);
}
```

- [x] **Step 3: Run tests to verify failure**

```powershell
cmake --build build --target gl_game_tests gl_assets_tests
build\bin\gl_game_tests.exe --test-case="door visual*,door mask*"
build\bin\gl_assets_tests.exe --test-case="level loader: statics*,level loader: door visual*"
```

Expected: compile errors / failing checks.

- [x] **Step 4: Implement game structs/helpers**

`level.hpp`:

```cpp
struct LevelStatic {
    std::uint32_t number = 0;
    std::int32_t x = 0, y = 0;
    gl::assets::Image image;
    std::string name;
    std::uint32_t flags = 0;
};

struct LevelDoor {
    std::string name;
    std::int32_t state = 0;
    std::vector<std::pair<std::int32_t, std::int32_t>> cells;
    std::vector<std::pair<std::int32_t, std::int32_t>> alt_cells;
    std::string static_name;
    bool inverted = false;
    bool visual_open() const { return (state != 0) != inverted; }
};
```

`door_runtime.hpp` add:

```cpp
bool apply_door_static(const LevelDoor &door, std::span<LevelStatic> statics);
```

`door_runtime.cpp`:

```cpp
bool apply_door_static(const LevelDoor &door, std::span<LevelStatic> statics) {
    bool found = false;
    for (LevelStatic &s : statics) {
        if (s.name != door.static_name) continue;
        found = true;
        if (door.visual_open()) s.flags &= ~2u;
        else s.flags |= 2u;
    }
    return found;
}

void rebuild_door_masks(std::span<const LevelDoor> doors, MaskCellGrid &grid) {
    if (grid.width <= 0 || grid.height <= 0) return;
    grid.alt.assign(static_cast<std::size_t>(grid.width) * grid.height, 0);
    for (const LevelDoor &door : doors) {
        if (door.visual_open()) continue;
        for (const auto &cell : door.alt_cells) {
            if (cell.first < 0 || cell.second < 0) continue;
            const int x = cell.first / 2;
            const int y = cell.second / 2;
            if (x >= grid.width || y >= grid.height) continue;
            grid.alt[static_cast<std::size_t>(y) * grid.width + x] = 1;
        }
    }
}
```

`resolve_level_door`: after finding LVL door, find cg group (existing) and alt group by `lvl_door->alt_group`:

```cpp
    const auto alt = std::find_if(cell_groups.begin(), cell_groups.end(),
        [&](const gl::assets::LvlCellGroup &g) { return g.name == lvl_door->alt_group; });
    ...
    resolved.alt_cells = ...; // if alt != end
    resolved.static_name = lvl_door->static_name;
    resolved.inverted = door.is_inversed != 0;
```

Missing alt group: leave `alt_cells` empty (valid door).

- [x] **Step 5: Loader order + initial apply**

`level_loader.cpp`: remove `static_descriptions` + `stable_sort` and iterate `lvl->statics` directly; fill `object.name = description.name; object.flags = static_cast<std::uint32_t>(description.param1) | (static_cast<std::uint32_t>(description.param2) << 16);`.

After the statics loop (after line ~228), apply SEF door state:

```cpp
        for (const LevelDoor &door : level.doors) {
            if (!apply_door_static(door, level.statics))
                warn("level '" + level.name + "': door '" + door.name +
                     "' has no matching static '" + door.static_name + "'");
        }
```

(Initial `rebuild_door_masks` at line 133 already runs after `level.doors` is built; it now uses `alt_cells`, so no move needed.)

- [x] **Step 6: Run task tests to pass**

```powershell
cmake --build build --target gl_game_tests gl_assets_tests
build\bin\gl_game_tests.exe
build\bin\gl_assets_tests.exe --test-case="*level loader*"
```

Expected: PASS (with `GL_GAME_DIR` for real tests).

---

### Task 3: App — draw only visible statics, update on set_door_state

**Files:**
- Modify: `src/app/include/gl/app/level_screen.hpp` (`Sprite`, `statics_`)
- Modify: `src/app/src/level_screen.cpp` (~177, ~314-325, ~206-215, ~593-597, ~1080)
- Test: real `tests/game/test_real_doors.cpp` (add visual/alt assertions) + visual gate

**Interfaces:**
- `Sprite{texture, level_index, x, y}`; visibility read from `level_.statics[level_index].flags`.
- `set_door_state` updates walkable/state, then `apply_door_static` for the named door and `rebuild_door_masks(level_.doors, level_.mask_cells)`.

- [x] **Step 1: Write failing real test**

In `tests/game/test_real_doors.cpp` add:

```cpp
TEST_CASE("real l6_2_2 door statics follow open state" * doctest::skip(!game_dir_available())) {
    auto vfs = gl::assets::GameVfs::mount(std::getenv("GL_GAME_DIR"));
    REQUIRE(vfs.has_value());
    auto level = gl::game::load_level(vfs.value(), "l6_2_2");
    REQUIRE(level.has_value());
    auto static_named = [&](std::string_view name) -> const gl::game::LevelStatic* {
        for (const auto &s : level->statics) if (s.name == name) return &s;
        return nullptr;
    };
    const auto *open = static_named("L6_2_2_static_1");
    REQUIRE(open != nullptr);
    CHECK((open->flags & 2u) == 0);
    const auto *closed = static_named("L6_2_2_static_4");
    REQUIRE(closed != nullptr);
    CHECK((closed->flags & 2u) != 0);
    const auto *door = find_door(level.value(), "door_to_holl");
    REQUIRE(door != nullptr);
    CHECK(door->alt_cells.size() == 133);
}
```

- [x] **Step 2: Run to verify failure**

```powershell
cmake --build build --target gl_assets_real_tests  # or gl_game_tests if real door test lives there
build\bin\gl_assets_real_tests.exe --test-case="real l6_2_2 door statics*"
```

Expected: FAIL (static flags not populated / alt cells missing).

- [x] **Step 3: Implement LevelScreen**

`Sprite`:

```cpp
    struct Sprite {
        gl::render::Texture texture;
        std::size_t level_index = 0;
        std::int32_t x = 0;
        std::int32_t y = 0;
    };
```

Loader (~314): `screen.statics_.push_back(Sprite{std::move(created.value()), index, object.x, object.y});` with an index loop (`for (std::size_t index = 0; index < level_.statics.size(); ++index)`).

Render (~593):

```cpp
    for (const auto& sprite : statics_) {
        const auto& object = level_.statics[sprite.level_index];
        if ((object.flags & 1u) == 0 || (object.flags & 2u) == 0) continue;
        gl::render::draw_texture(renderer, sprite.texture, camera_,
                                 static_cast<float>(sprite.x), static_cast<float>(sprite.y),
                                 screen_w_, screen_h_);
    }
```

`set_door_state` after updating `level_.doors`:

```cpp
    for (gl::game::LevelDoor &door : level_.doors) {
        if (door.name != name) continue;
        if (!gl::game::apply_door_static(door, level_.statics))
            gl::log(gl::LogLevel::warning, "door '" + door.name + "' has no static '" + door.static_name + "'");
        gl::game::rebuild_door_masks(level_.doors, level_.mask_cells);
        break;
    }
```

Debug overlay (~1080) stays drawing all `statics_`.

- [x] **Step 4: Build and run app tests/screenshots**

```powershell
cmake --build build
build\bin\gl_game_tests.exe
build\bin\glview_screenshot_tests.exe
```

Expected: PASS (no golden hash checks; screenshot suite 11/11).

---

### Task 4: Full verification + docs closure

**Files:**
- Modify: `docs/STATUS.md`, `docs/PROJECT.md`, `docs/research/parity-matrix.md`, `docs/DECISIONS.md`
- Modify: `docs/research/doors-visual-open-close.md` (implementation note)

- [x] **Step 1: Full test suite**

```powershell
ctest --test-dir build --output-on-failure
```

Expected: full `ctest` green with `GL_GAME_DIR` (heavy real suites included). Record duration/result.

- [x] **Step 2: Docs**

- `parity-matrix`: P1-2/P1-12/A8-5 `partial` → `verified` (visibility + alt-cells fixed); P1-12c row closed; add P1-12d row `verified`.
- `STATUS`: append P1-12d section (fix files, tests, ctest result, residual hover/`.ssh`/sync), remove P1-12d backlog row or mark closed, update P0–P1 tally (expected **20 verified / 10 partial / 1 unverified / 0 contradicted / 1 superseded (32)**).
- `PROJECT`: P1 paragraph note implementation done; `DECISIONS` add **D-146** with exact fix and evidence.
- Research doc: append "Implementation (P1-12d)" section with files/tests.

- [x] **Step 3: Encoding check**

```powershell
foreach ($p in 'docs\STATUS.md','docs\PROJECT.md','docs\DECISIONS.md','docs\research\parity-matrix.md','docs\research\doors-visual-open-close.md') {
  $b=[IO.File]::ReadAllBytes($p); "$p nul=$((($b|?{$_ -eq 0}).Count)) bom=$($b.Length -ge 3 -and $b[0] -eq 0xEF -and $b[1] -eq 0xBB -and $b[2] -eq 0xBF)"
}
```

Expected: `nul=0`, `bom=False`.

- [x] **Step 4: Manual visual gate (user)**

`l6_2_2`: открытые `door_to_holl`/`door_lamp_room`/`door_cand_room` выглядят открытыми;
`set_door_state`/скрипт закрывает/открывает — визуал меняется. Агент pass не подтверждает.

---

## Self-Review

- **Spec coverage:** data (Task 1), flags/alt/visual/loader (Task 2), render/set_door_state (Task 3), tests/docs (Tasks 2–4).
- **Placeholders:** нет; код/сигнатуры/ожидаемые значения приведены. Тест имени статиков в Task 2 требует literal-массив имён (использовать `static_0,1,4,5,3,6,2`).
- **Type consistency:** `LevelStatic.flags`, `LevelDoor.alt_cells/static_name/inverted/visual_open`, `apply_door_static`, `rebuild_door_masks` совпадают между задачами.
