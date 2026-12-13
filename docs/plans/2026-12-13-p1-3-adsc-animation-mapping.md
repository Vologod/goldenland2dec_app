# P1-3 ADSC animation mapping — implementation plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Грузить анимации по `ADSC.number` (`anim_<number>.csx` + `lao[number]`, одна запись на описание) и закрыть P1-3.

**Architecture:** Fix блока анимаций в `level_loader.cpp` (кэш по номеру, file order, без sort/min); real-тесты на `l1_1/l3_2/l4_1/l4_2/l89_1_a`; docs/closure.

**Tech Stack:** C++20, doctest, `gl_assets` (`GameVfs`, `parse_lvl`, `parse_lao`, `decode_csx`, `slice_csx_frames`), `gl_game::load_level`.

## Global Constraints

- Оригинал: `anims[desc.number]` (render `0x1202d47`), файл `anim_<number>`, LAO по номеру; без sort/min. Research §0–§3.
- Production-код только `src/game/src/level_loader.cpp`; тесты — `tests/assets/test_level_loader.cpp`.
- Out-of-range `number` → `lao.back()` (stale, inferred); missing `anim_<number>` → warn+skip.
- Docs UTF-8 без BOM; TDD red→green; focused после задачи, полный `ctest` — closure.
- Коммит после задачи; не пушить без указания.

**Toolchain:**

```powershell
$tools="I:\goldenland2dec\.local\toolchains"
$env:PATH="$tools\llvm-mingw-20261006-ucrt-x86_64\bin;$tools\ninja;$tools\cmake\cmake-4.4.4-windows-x86_64\bin;$env:PATH"
$env:GL_GAME_DIR="I:\Games\Златогорье-2"
```

---

### Task 1: Tests + loader fix (TDD)

**Files:**
- Modify: `tests/assets/test_level_loader.cpp`
- Modify: `src/game/src/level_loader.cpp`

**Interfaces:**
- Consumes: `load_level`, `parse_lvl`, `parse_lao`, `decode_csx`, `slice_csx_frames`.
- Produces: номерной маппинг; real-тесты на проблемных уровнях.

- [ ] **Step 1: Обновить `l1_1` и добавить tests**

В `test_level_loader.cpp`:
- В namespace добавить helpers:

```cpp
std::vector<LaoInfo> level_lao(GameVfs& vfs, const std::string& pack) {
    auto data = vfs.read("levels/pack/" + pack + "/data/animated/" + pack + ".lao");
    REQUIRE(data.has_value());
    auto lao = parse_lao(data.value());
    REQUIRE(lao.has_value());
    return std::move(lao.value());
}

std::uint32_t animation_width(GameVfs& vfs, const std::string& pack,
                              std::uint32_t number) {
    auto data = vfs.read("levels/pack/" + pack + "/bitmaps/animated/anim_" +
                         std::to_string(number) + ".csx");
    REQUIRE(data.has_value());
    auto csx = decode_csx(data.value());
    REQUIRE(csx.has_value());
    return csx->width;
}
```

- В `l1_1` тесте заменить цикл по анимациям на номерной:

```cpp
    auto lvl_data = vfs->read("levels/lvl/l1_1.lvl");
    REQUIRE(lvl_data.has_value());
    auto lvl = parse_lvl(lvl_data.value());
    REQUIRE(lvl.has_value());
    REQUIRE(level->animations.size() == lvl->animations.size());
    for (std::size_t i = 0; i < level->animations.size(); ++i) {
        const auto &animation = level->animations[i];
        const auto &description = lvl->animations[i];
        CHECK(animation.number == description.number);
        CHECK(animation.x == description.x);
        CHECK(animation.y == description.y);
        REQUIRE(animation.number < lao->size());
        const auto &info = lao->at(animation.number);
        CHECK(animation.delay_ms == info.delay);
        auto csx_data = vfs->read("levels/pack/l1_1/bitmaps/animated/anim_" +
                                  std::to_string(animation.number) + ".csx");
        REQUIRE(csx_data.has_value());
        auto csx = decode_csx(csx_data.value());
        REQUIRE(csx.has_value());
        CHECK(animation.frames.front().width == csx->width);
        CHECK(animation.frames.size() ==
              (static_cast<std::size_t>(csx->height) + info.height - 1) / info.height);
    }
```

- Добавить в конец файла:

```cpp
TEST_CASE("level loader: animations map by ADSC number (l3_2)" *
          doctest::skip(!game_dir_available())) {
    const char *dir = std::getenv("GL_GAME_DIR");
    REQUIRE(dir != nullptr);
    auto vfs = GameVfs::mount(dir);
    REQUIRE(vfs.has_value());
    auto level = gl::game::load_level(vfs.value(), "l3_2");
    REQUIRE(level.has_value());
    const std::array<std::uint32_t, 3> numbers = {1, 0, 0};
    const std::array<std::pair<int, int>, 3> positions = {
        {{432, 783}, {2087, 230}, {579, -272}}};
    auto lao = level_lao(vfs.value(), "l3_2");
    REQUIRE(level->animations.size() == numbers.size());
    for (std::size_t i = 0; i < numbers.size(); ++i) {
        const auto &animation = level->animations[i];
        CHECK(animation.number == numbers[i]);
        CHECK(animation.x == positions[i].first);
        CHECK(animation.y == positions[i].second);
        CHECK(animation.frames.front().width ==
              animation_width(vfs.value(), "l3_2", numbers[i]));
        CHECK(animation.delay_ms == lao[numbers[i]].delay);
    }
}

TEST_CASE("level loader: duplicate ADSC number draws one file twice (l4_1)" *
          doctest::skip(!game_dir_available())) {
    const char *dir = std::getenv("GL_GAME_DIR");
    REQUIRE(dir != nullptr);
    auto vfs = GameVfs::mount(dir);
    REQUIRE(vfs.has_value());
    auto level = gl::game::load_level(vfs.value(), "l4_1");
    REQUIRE(level.has_value());
    REQUIRE(level->animations.size() == 2);
    CHECK(level->animations[0].number == 0);
    CHECK(level->animations[1].number == 0);
    CHECK(level->animations[0].x == 57);
    CHECK(level->animations[0].y == 305);
    CHECK(level->animations[1].x == 1932);
    CHECK(level->animations[1].y == 691);
    const std::uint32_t width = animation_width(vfs.value(), "l4_1", 0);
    CHECK(level->animations[0].frames.front().width == width);
    CHECK(level->animations[1].frames.front().width == width);
}

TEST_CASE("level loader: duplicate ADSC number draws one file twice (l4_2)" *
          doctest::skip(!game_dir_available())) {
    const char *dir = std::getenv("GL_GAME_DIR");
    REQUIRE(dir != nullptr);
    auto vfs = GameVfs::mount(dir);
    REQUIRE(vfs.has_value());
    auto level = gl::game::load_level(vfs.value(), "l4_2");
    REQUIRE(level.has_value());
    REQUIRE(level->animations.size() == 2);
    CHECK(level->animations[0].number == 0);
    CHECK(level->animations[1].number == 0);
    CHECK(level->animations[0].x == 2159);
    CHECK(level->animations[0].y == 1789);
    CHECK(level->animations[1].x == 2523);
    CHECK(level->animations[1].y == 1577);
}

TEST_CASE("level loader: l89_1_a uses anim_4 with stale LAO" *
          doctest::skip(!game_dir_available())) {
    const char *dir = std::getenv("GL_GAME_DIR");
    REQUIRE(dir != nullptr);
    auto vfs = GameVfs::mount(dir);
    REQUIRE(vfs.has_value());
    auto level = gl::game::load_level(vfs.value(), "l89_1_a");
    REQUIRE(level.has_value());
    const std::array<std::uint32_t, 4> numbers = {1, 2, 4, 0};
    const std::array<std::pair<int, int>, 4> positions = {
        {{688, 1106}, {982, 2148}, {2200, 1866}, {1388, 2395}}};
    auto lao = level_lao(vfs.value(), "l89_1_a");
    REQUIRE(level->animations.size() == numbers.size());
    for (std::size_t i = 0; i < numbers.size(); ++i) {
        CHECK(level->animations[i].number == numbers[i]);
        CHECK(level->animations[i].x == positions[i].first);
        CHECK(level->animations[i].y == positions[i].second);
        CHECK(level->animations[i].frames.front().width ==
              animation_width(vfs.value(), "l89_1_a", numbers[i]));
    }
    const auto &animation4 = level->animations[2];
    CHECK(animation4.frames.size() == 50);
    CHECK(animation4.delay_ms == lao.back().delay);
}
```

- [ ] **Step 2: Убедиться, что тесты падают**

```powershell
$env:PATH="I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin;I:\goldenland2dec\.local\toolchains\ninja;I:\goldenland2dec\.local\toolchains\cmake\cmake-4.4.4-windows-x86_64\bin;$env:PATH"
$env:GL_GAME_DIR="I:\Games\Златогорье-2"
cmake --build build --target gl_assets_real_tests
build\bin\gl_assets_real_tests.exe --test-case="*ADSC*,*duplicate ADSC*,*stale LAO*" --success
```

Expected: FAIL на l3_2/l4_1/l89_1_a (старый sort/min).

- [ ] **Step 3: Реализовать номерной маппинг**

`src/game/src/level_loader.cpp`: добавить `#include <map>` и
`#include <set>`; заменить блок `if (!lao.empty()) { … }` (≈:224-269) на
код из спеки §3 (кэш `std::map<std::uint32_t, LevelAnimation>`, `std::set`
failed, `anim_<number>`, `lao[min(number, lao.size()-1)]`, копия frames с
x/y описания, file order). Удалить `stable_sort` и warning
`descriptions.size() != lao.size()`.

- [ ] **Step 4: Прогнать real-тесты**

```powershell
cmake --build build --target gl_assets_real_tests
build\bin\gl_assets_real_tests.exe --test-case="*level loader*" --success
```

Expected: все `level loader` кейсы зелёные (l1_1/l3_2/l4_1/l4_2/l89_1_a,
statics, missing).

- [ ] **Step 5: Коммит**

```powershell
git add src/game/src/level_loader.cpp tests/assets/test_level_loader.cpp
git commit -m "fix: map level animations by ADSC number (P1-3)"
```

---

### Task 2: Closure — docs, matrix, STATUS, D-140, full ctest

**Files:**
- Modify: `docs/research/parity-audit-p0-p1-2026-12-13.md`
- Modify: `docs/research/parity-matrix.md`
- Modify: `docs/STATUS.md`
- Modify: `docs/DECISIONS.md`

- [ ] **Step 1: Research P1-3 — fixed note**

В §0/§3 добавить: `Fixed 2026-12-13 (D-140): level_loader maps each ADSC
description to anim_<number>.csx + lao[number] in file order; duplicate
numbers draw the same file at each position; out-of-range number uses
lao.back() (stale, inferred). Tests: l1_1/l3_2/l4_1/l4_2/l89_1_a.`
Убрать/пометить прежний verdict как pre-fix.

- [ ] **Step 2: Matrix P1-3**

P1-3 → `verified` с реализацией (`level_loader.cpp` animation block) и
тестами (`test_level_loader.cpp` cases); заменить contradiction-gap.

- [ ] **Step 3: STATUS**

- Закрыть P1-3 в backlog (`closed 2026-12-13, D-140`).
- Добавить секцию `## P1-3 — ADSC animation mapping (completed 2026-12-13)`
  с fix, тестами, residual (`lao.back()` stale inferred; P0-19 ceil/floor
  отдельно), manual visual gate (пользователь: анимации на
  `l3_2/l4_1/l4_2/l89_1_a`).
- Live tally: было 17 verified / 1 contradicted; после P1-3 → 18 verified /
  0 contradicted (обновить STATUS/PROJECT/DECISIONS/research сводку).

- [ ] **Step 4: D-140**

```markdown
| D-140 | 2026-12-13 | P1-3 ADSC animation mapping: the Client loader builds `anims[i]` from `anim_<i>.csx`/`lao[i]` for `i=0..max(number)` and the render draws `anims[desc.number]` at `(desc.x,desc.y)`; effectively one animation per description, file/slice chosen by `description.number`. The port now loads `anim_<number>.csx` + `lao[number]` per description in file order (cache per number), duplicates draw the same file at each position, and out-of-range numbers use `lao.back()` (stale, inferred). P1-3 closed. | Binary evidence `0x1202da47`/`0x1202aeb6`; fixes l3_2/l4_1/l4_2/l89_1_a. Tests l1_1/l3_2/l4_1/l4_2/l89_1_a. |
```

- [ ] **Step 5: Полный ctest**

```powershell
$env:PATH="I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin;I:\goldenland2dec\.local\toolchains\ninja;I:\goldenland2dec\.local\toolchains\cmake\cmake-4.4.4-windows-x86_64\bin;$env:PATH"
$env:GL_GAME_DIR="I:\Games\Златогорье-2"
cmake --build build
ctest --test-dir build --output-on-failure
```

Expected: 23/23 зелёные (включая `gl_assets_real_tests` и screenshot);
время записать в STATUS. Не ослаблять; при падении — BLOCKED.

- [ ] **Step 6: Encoding и коммит**

```powershell
foreach ($p in 'docs\research\parity-audit-p0-p1-2026-12-13.md','docs\research\parity-matrix.md','docs\STATUS.md','docs\PROJECT.md','docs\DECISIONS.md') {
  $b=[IO.File]::ReadAllBytes($p); "$p nul=$((($b|?{$_ -eq 0}).Count)) bom=$($b.Length -ge 3 -and $b[0] -eq 0xEF -and $b[1] -eq 0xBB -and $b[2] -eq 0xBF)"
}
git add docs/research/parity-audit-p0-p1-2026-12-13.md docs/research/parity-matrix.md docs/STATUS.md docs/PROJECT.md docs/DECISIONS.md
git commit -m "docs: close P1-3 ADSC animation mapping"
```

---

## Self-Review (выполнено автором плана)

- **Spec coverage:** fix → Task 1; docs/closure/ctest → Task 2.
- **Placeholders:** нет; out-of-range stale обработан явно.
- **Type consistency:** `LevelAnimation{numer,x,y,delay_ms,frames}` не
  меняется; `std::map<uint32_t, LevelAnimation>` кэш; `lao[min(number,n-1)]`.
- **Risk:** stale `lao.back()` inferred; тесты декодируют крупный anim_4
  (1400×41700) разово.
