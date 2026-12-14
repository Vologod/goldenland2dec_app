# P0-19 + P0-16 animation edges — implementation plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Привести нарезку кадров к floor (remainder dropped) и `delay==0` к 1 ms; закрыть P0-19/P0-16.

**Architecture:** Минимальные fixes `slice_csx_frames` и `animation_frame_index`; unit-тесты (TDD); docs/closure.

**Tech Stack:** C++20, doctest, `gl_assets`/`gl_render`.

## Global Constraints

- Оригинал: `idiv` floor/remainder dropped (`0x120215f7`); `delay<=0 → 1` (`0x12021721`/`0x1202182a`).
- Production-код только `src/assets/src/csx_frames.cpp`, `src/render/src/animation.cpp`.
- Сохранить guard `frame_height==0`/`>height` (port-защита); person animations не трогать.
- Docs UTF-8; TDD; focused после задачи, полный `ctest` — closure.
- Коммит после задачи; не пушить без указания.

**Toolchain:**

```powershell
$tools="I:\goldenland2dec\.local\toolchains"
$env:PATH="$tools\llvm-mingw-20261006-ucrt-x86_64\bin;$tools\ninja;$tools\cmake\cmake-4.4.4-windows-x86_64\bin;$env:PATH"
$env:GL_GAME_DIR="I:\Games\Златогорье-2"
```

---

### Task 1: Tests + fixes (TDD)

**Files:**
- Modify: `tests/assets/test_csx_frames.cpp`
- Modify: `tests/render/test_animation.cpp`
- Modify: `src/assets/src/csx_frames.cpp`
- Modify: `src/render/src/animation.cpp`

- [ ] **Step 1: Обновить/добавить тесты**

`test_csx_frames.cpp`: заменить `CSX frames: last frame may be shorter` на:

```cpp
TEST_CASE("CSX frames: drops the remainder rows (floor)") {
    const CsxImage image = make_strip();
    auto result = slice_csx_frames(image, 4);
    REQUIRE(result.has_value());
    const auto& frames = result.value();
    REQUIRE(frames.size() == 1);
    CHECK(frames[0].height == 4);
    CHECK(frames[0].rgba.size() == 8);
    CHECK(frames[0].rgba[7].r == 31);
}

TEST_CASE("CSX frames: floor slicing with a non-divisible strip") {
    CsxImage image;
    image.width = 2;
    image.height = 5;
    for (std::uint32_t row = 0; row < image.height; ++row)
        for (std::uint32_t column = 0; column < image.width; ++column)
            image.rgba.push_back(Rgba{static_cast<std::uint8_t>(row),
                                      static_cast<std::uint8_t>(column), 0, 255});
    auto result = slice_csx_frames(image, 2);
    REQUIRE(result.has_value());
    REQUIRE(result->size() == 2);
    CHECK(result->at(0).height == 2);
    CHECK(result->at(1).height == 2);
}
```

`test_animation.cpp`: заменить `returns 0 for a zero delay` на:

```cpp
TEST_CASE("animation_frame_index treats a zero delay as one millisecond") {
    CHECK(gl::render::animation_frame_index(0, 0, 4) == 0);
    CHECK(gl::render::animation_frame_index(1, 0, 4) == 1);
    CHECK(gl::render::animation_frame_index(4, 0, 4) == 0);
    CHECK(gl::render::animation_frame_index(501, 0, 4) == 1);
}
```

- [ ] **Step 2: Убедиться, что тесты падают**

```powershell
$env:PATH="I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin;I:\goldenland2dec\.local\toolchains\ninja;I:\goldenland2dec\.local\toolchains\cmake\cmake-4.4.4-windows-x86_64\bin;$env:PATH"
cmake --build build --target gl_assets_tests camera_tests
build\bin\gl_assets_tests.exe --test-case="*CSX frames*"
build\bin\camera_tests.exe --test-case="*animation_frame_index*"
```

Expected: FAIL (ceil/2 кадра; delay 0 → 0).

- [ ] **Step 3: Исправить `slice_csx_frames`**

`src/assets/src/csx_frames.cpp`: `frame_count = image.height / frame_height`
(floor); цикл `for (std::size_t i = 0; i < frame_count; ++i)` с
`top = i*frame_height`, `rows = frame_height`; остаток не читать. Guard
`frame_height==0 || frame_height > image.height` оставить; если
`frame_count==0` — format error.

- [ ] **Step 4: Исправить `animation_frame_index`**

`src/render/src/animation.cpp`:

```cpp
std::size_t animation_frame_index(std::uint64_t elapsed_ms, std::uint32_t delay_ms,
                                  std::size_t frame_count) {
    if (frame_count == 0) return 0;
    const std::uint64_t delay = delay_ms == 0 ? 1 : delay_ms;
    return static_cast<std::size_t>((elapsed_ms / delay) % frame_count);
}
```

- [ ] **Step 5: Прогнать focused-тесты**

```powershell
cmake --build build --target gl_assets_tests camera_tests
build\bin\gl_assets_tests.exe
build\bin\camera_tests.exe
```

Expected: зелёные (включая обновлённые CSX frames и animation).

- [ ] **Step 6: Коммит**

```powershell
git add src/assets/src/csx_frames.cpp src/render/src/animation.cpp tests/assets/test_csx_frames.cpp tests/render/test_animation.cpp
git commit -m "fix: floor CSX frame slicing and zero-delay animation (P0-19/P0-16)"
```

---

### Task 2: Closure — docs, matrix, STATUS, D-141, full ctest

**Files:**
- Modify: `docs/research/parity-audit-p0-p1-2026-12-13.md`
- Modify: `docs/research/parity-matrix.md`
- Modify: `docs/STATUS.md`
- Modify: `docs/PROJECT.md`
- Modify: `docs/DECISIONS.md`

- [ ] **Step 1: Research notes**

P0-19: `Fixed 2026-12-13, closed 2026-12-14 (D-141): floor slice (height/frame_height), remainder dropped, no short frame; tests test_csx_frames.cpp. Retail 0/83 non-divisible → no data change; l89_1_a 41700/834=50 unchanged.`
P0-16: `Fixed 2026-12-13, closed 2026-12-14 (D-141): delay_ms==0 → 1 ms in animation_frame_index (Client 0x12021721/0x1202182a); tests test_animation.cpp. Retail 0/84 zero delays.`

- [ ] **Step 2: Matrix**

P0-19 → `verified` (floor; impl `csx_frames.cpp`, test `test_csx_frames.cpp`).
P0-16 → `verified` (`delay<=0→1`; impl `animation.cpp`, test
`test_animation.cpp`). Убрать partial-gap.

- [ ] **Step 3: STATUS/PROJECT/D-141**

- STATUS: закрыть P0-19/P0-16 строки (closed 2026-12-14, D-141); добавить
  секцию `## P0-19/P0-16 — animation edges (completed 2026-12-14)` с
  fix/тестами/ctest/residual (frame_height>height clamp — port guard;
  retail 0/83,0/84).
- Tally: было `18 verified / 12 partial / 1 unverified / 0 contradicted /
  1 superseded`; после двух verified → **19 verified / 11 partial /
  1 unverified / 0 contradicted / 1 superseded** (superseded by D-141: 19/11;
  P0-16 уже был verified до фикса, инкремент только от P0-19; исходная оценка
  20/10 ошибочна). Обновить STATUS/PROJECT/
  DECISIONS/research сводку; старые — как snapshots.
- D-141:

```markdown
| D-141 | 2026-12-14 | P0-19/P0-16 animation edges: CSX frame slicing uses the Client's floor division (`image_height / frame_height`, remainder dropped, no short last frame; `0x120215f7`), and `animation_frame_index` treats `delay_ms==0` as 1 ms (`0x12021721`/`0x1202182a`). Retail has 0/83 non-divisible heights and 0/84 zero delays, so no current data changes; `l89_1_a` anim_4 (41700/834=50) unchanged. | Binary evidence; tests test_csx_frames/test_animation. Residual: `frame_height > image.height` remains a port guard (original clamps). |
```

- [ ] **Step 4: Полный ctest**

```powershell
$env:PATH="I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin;$tools\ninja;$tools\cmake\cmake-4.4.4-windows-x86_64\bin;$env:PATH"
$env:GL_GAME_DIR="I:\Games\Златогорье-2"
cmake --build build
ctest --test-dir build --output-on-failure
```

Expected: 23/23; время в STATUS. Не ослаблять; при падении — BLOCKED.

- [ ] **Step 5: Encoding и коммит**

```powershell
foreach ($p in 'docs\research\parity-audit-p0-p1-2026-12-13.md','docs\research\parity-matrix.md','docs\STATUS.md','docs\PROJECT.md','docs\DECISIONS.md') {
  $b=[IO.File]::ReadAllBytes($p); "$p nul=$((($b|?{$_ -eq 0}).Count)) bom=$($b.Length -ge 3 -and $b[0] -eq 0xEF -and $b[1] -eq 0xBB -and $b[2] -eq 0xBF)"
}
git add docs/research/parity-audit-p0-p1-2026-12-13.md docs/research/parity-matrix.md docs/STATUS.md docs/PROJECT.md docs/DECISIONS.md
git commit -m "docs: close P0-19/P0-16 animation edges"
```

---

## Self-Review (выполнено автором плана)

- **Spec coverage:** P0-19 → Task 1 Step 3; P0-16 → Step 4; docs → Task 2.
- **Placeholders:** нет; guard/residual заданы.
- **Type consistency:** `slice_csx_frames`/`animation_frame_index` сигнатуры
  не меняются; тесты используют существующие helpers.
