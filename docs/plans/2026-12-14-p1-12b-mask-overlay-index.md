# P1-12b mask overlay index fix — implementation plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax.

**Goal:** Выбирать mask overlay по исходному индексу маски (не по дублирующемуся `number`), исправить открытые двери на `l6_2_2`.

**Architecture:** `LevelMask.index` из `lvl->masks`; `MaskOverlay.index`; draw по `(*cell)[sub].mask`; real test на `l6_2_2`; closure.

## Global Constraints

- Root cause: duplicate mask `number` (72/68) → draw by number picks first overlay at wrong x/y.
- Only `level.hpp`, `level_loader.cpp`, `level_screen.hpp`, `level_screen.cpp`, `test_level_loader.cpp`.
- Alt per entry retained; unique-number behavior unchanged.
- TDD; focused; full `ctest` in closure; no push; docs UTF-8.

---

### Task 1: index-based overlay + test

**Files:**
- Modify: `src/game/include/gl/game/level.hpp`, `src/game/src/level_loader.cpp`
- Modify: `src/app/include/gl/app/level_screen.hpp`, `src/app/src/level_screen.cpp`
- Test: `tests/assets/test_level_loader.cpp`

- [ ] **Step 1: Failing real test (l6_2_2 duplicates)**

Добавить в `test_level_loader.cpp`:
```cpp
TEST_CASE("level loader: duplicate mask numbers keep distinct source indices" *
          doctest::skip(!game_dir_available())) {
    const char *dir = std::getenv("GL_GAME_DIR");
    REQUIRE(dir != nullptr);
    auto vfs = GameVfs::mount(dir);
    REQUIRE(vfs.has_value());
    auto level = gl::game::load_level(vfs.value(), "l6_2_2");
    REQUIRE(level.has_value());
    std::map<std::uint32_t, std::vector<std::size_t>> by_number;
    for (std::size_t i = 0; i < level->masks.size(); ++i) {
        CHECK(level->masks[i].index == i);
        by_number[level->masks[i].number].push_back(level->masks[i].index);
    }
    REQUIRE(by_number.count(72) == 1);
    REQUIRE(by_number[72].size() == 2);
    CHECK(by_number[72][0] != by_number[72][1]);
    for (const auto& cell : level->mask_cells.cells) {
        for (std::size_t sub = 0; sub < 4; ++sub) {
            const std::uint16_t id = cell[sub].mask;
            if (id == 0xFFFF) continue;
            REQUIRE(id < level->masks.size());
            CHECK(level->masks[id].index == id);
        }
    }
}
```
Добавить `#include <map>`.

- [ ] **Step 2: Red**

```powershell
$env:PATH="I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin;$tools\ninja;$tools\cmake\cmake-4.4.4-windows-x86_64\bin;$env:PATH"
$env:GL_GAME_DIR="I:\Games\Златогорье-2"
cmake --build build --target gl_assets_real_tests
build\bin\gl_assets_real_tests.exe --test-case="*distinct source indices*" --success
```
Expected: FAIL/compile (нет `index`).

- [ ] **Step 3: Data**

`level.hpp` `LevelMask`: `std::uint32_t index = 0;`.
`level_loader.cpp`: маски цикл по индексу:
```cpp
        level.masks.reserve(lvl->masks.size());
        for (std::size_t mask_index = 0; mask_index < lvl->masks.size(); ++mask_index) {
            const LvlMask &mask = lvl->masks[mask_index];
            ...
            LevelMask object;
            object.index = static_cast<std::uint32_t>(mask_index);
            object.number = mask.number;
            ...
        }
```

- [ ] **Step 4: App overlay by index**

`level_screen.hpp` `MaskOverlay`: `std::uint32_t index = 0;` (после `number`).
`level_screen.cpp` сборка `masks_`: `MaskOverlay{..., mask.number, mask.index}` (порядок полей) или заполнить `overlay.index = mask.index`.
`draw_rect_masks`: заменить поиск по `number`:
```cpp
                const MaskOverlay *mask = nullptr;
                for (const MaskOverlay &candidate : masks_) {
                    if (candidate.index == index) {
                        mask = &candidate;
                        break;
                    }
                }
```
(`index` — уже `const std::uint16_t index = (*cell)[sub].mask;`; `number` больше не нужен для поиска, но оставить для диагностики.)

- [ ] **Step 5: Green + screenshot**

```powershell
cmake --build build --target gl_assets_real_tests glview glgame glview_screenshot_tests
build\bin\gl_assets_real_tests.exe --test-case="*level loader*" --success
build\bin\glview_screenshot_tests.exe
```
Expected: real 9/9 (или +1), screenshot 11/11.

- [ ] **Step 6: Commit**

```powershell
git add src/game/include/gl/game/level.hpp src/game/src/level_loader.cpp src/app/include/gl/app/level_screen.hpp src/app/src/level_screen.cpp tests/assets/test_level_loader.cpp
git commit -m "fix: select mask overlays by source index (P1-12b)"
```

---

### Task 2: Closure — docs, D-144, full ctest

**Files:**
- Modify: `docs/research/parity-matrix.md`, `docs/STATUS.md`, `docs/DECISIONS.md`

- [ ] **Step 1: Docs**

- Matrix P1-12: note duplicate-number fix (index-based overlay).
- STATUS: `## P1-12b — mask overlay index fix (completed 2026-12-14)` with root cause/fix/tests/ctest/manual gate; P1-12 remains verified.
- D-144: duplicate mask number → index-based overlay; unique unchanged; alt per entry.
- Tally unchanged 20/10/1/0/1.

- [ ] **Step 2: Full ctest**

```powershell
$env:PATH="I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin;$tools\ninja;$tools\cmake\cmake-4.4.4-windows-x86_64\bin;$env:PATH"
$env:GL_GAME_DIR="I:\Games\Златогорье-2"
cmake --build build
ctest --test-dir build --output-on-failure
```
Expected 23/23; время в STATUS. При падении — BLOCKED.

- [ ] **Step 3: Encoding/commit**

```powershell
foreach ($p in 'docs/research/parity-matrix.md','docs/STATUS.md','docs/DECISIONS.md') {
  $b=[IO.File]::ReadAllBytes($p); "$p nul=$((($b|?{$_ -eq 0}).Count)) bom=$($b.Length -ge 3 -and $b[0] -eq 0xEF -and $b[1] -eq 0xBB -and $b[2] -eq 0xBF)"
}
git add docs/research/parity-matrix.md docs/STATUS.md docs/DECISIONS.md
git commit -m "docs: close P1-12b mask overlay index fix"
```

---

## Self-Review

- **Spec coverage:** index data → Task 1 Steps 3–4; test → Step 1; docs/ctest → Task 2.
- **Placeholders:** нет.
- **Risk:** unique numbers unchanged; alt per entry; manual visual gate user.
