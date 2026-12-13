# P0-7 CSX transparency fix — implementation plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Исправить transparent-index CSX на оригинальное правило (ascending first, 0 на miss) и зафиксировать corpus counts быстрым real-тестом (P0-7 + CSX-часть P0-7-repro).

**Architecture:** Минимальный fix `decode_csx`; обновление/добавление unit-тестов (TDD); новый header-sweep real-тест `test_csx_real.cpp`; docs/matrix/STATUS/D-139; полный ctest в closure.

**Tech Stack:** C++20, doctest, `gl_assets` (`GameVfs`, `decode_csx`), CMake/Ninja.

## Global Constraints

- Оригинал — источник истины (`Client.dll 0x12006cb4`): ascending первый полный `u32` match; miss → поле не пишется (свежий объект 0). Без догадок.
- Production-код меняется только в `src/assets/src/csx.cpp`; тесты — `tests/assets/test_csx.cpp`, новый `tests/assets/test_csx_real.cpp`, `tests/assets/CMakeLists.txt`.
- RLE/limits/RGBA loop не менять.
- Docs UTF-8 без BOM (`nul=0`); markdown через `write`/`edit`.
- TDD: падающие тесты → fix → зелёные. Focused после задач; полный `ctest` — closure. `GL_GAME_DIR` для real-тестов.
- Коммит после каждой задачи; не пушить без указания.

**Toolchain:**

```powershell
$tools="I:\goldenland2dec\.local\toolchains"
$env:PATH="$tools\llvm-mingw-20261006-ucrt-x86_64\bin;$tools\ninja;$tools\cmake\cmake-4.4.4-windows-x86_64\bin;$env:PATH"
$env:GL_GAME_DIR="I:\Games\Златогорье-2"
```

---

### Task 1: Unit tests + fix (TDD)

**Files:**
- Modify: `tests/assets/test_csx.cpp`
- Modify: `src/assets/src/csx.cpp`

**Interfaces:**
- Consumes: `decode_csx`, `CsxImage::transparent_index`.
- Produces: исправленное правило; обновлённые/новые unit-тесты.

- [ ] **Step 1: Обновить тесты под оригинальное правило**

`test_csx.cpp`, кейс `CSX: fallback transparent index outside the palette is accepted`
(≈:90-103): ожидать `transparent_index == 0`, `indices == Bytes{0}`;
RGBA-проверки (0,0,0,0) оставить.

Кейс `CSX: duplicate palette entries resolve to the highest index` (≈:115-124):
переименовать в `...resolve to the first index`, ожидать
`transparent_index == 1` (первый индекс), `rgba[0].a == 0x00`.

Добавить после него:

```cpp
TEST_CASE("CSX: transparent index resolves to the first match at index zero") {
    std::vector<std::uint32_t> palette = {0x112233, 0x112233, 0x000000};
    Bytes rows = {0x6C, 0x01};
    std::vector<std::uint32_t> offsets = {0, 2};
    Bytes data = make_csx_with_transparent(rows, offsets, 1, 1, palette, 0x112233);
    auto img = decode_csx(data);
    REQUIRE(img.has_value());
    CHECK(img->transparent_index == 0);
    CHECK(img->rgba[0].a == 0x00);
}
```

- [ ] **Step 2: Убедиться, что тесты падают**

```powershell
$env:PATH="I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin;I:\goldenland2dec\.local\toolchains\ninja;I:\goldenland2dec\.local\toolchains\cmake\cmake-4.4.4-windows-x86_64\bin;$env:PATH"
cmake --build build --target gl_assets_tests
build\bin\gl_assets_tests.exe --test-case="*transparent*,*duplicate*"
```

Expected: FAIL (старый код даёт `0x56` и последний дубликат).

- [ ] **Step 3: Исправить `decode_csx`**

`src/assets/src/csx.cpp`, заменить блок (≈:36-42) на:

```cpp
        image.transparent_index = 0;
        for (std::size_t i = 0; i < image.palette_bgr.size(); ++i) {
            if (image.palette_bgr[i] == transparent_bgr) {
                image.transparent_index = static_cast<std::uint32_t>(i);
                break;
            }
        }
```

- [ ] **Step 4: Прогнать unit-тесты**

```powershell
cmake --build build --target gl_assets_tests
build\bin\gl_assets_tests.exe
```

Expected: все зелёные (включая обновлённые/новые CSX-кейсы).

- [ ] **Step 5: Коммит**

```powershell
git add src/assets/src/csx.cpp tests/assets/test_csx.cpp
git commit -m "fix: use the original first-match CSX transparent index (P0-7)"
```

---

### Task 2: Real CSX transparency sweep (repro)

**Files:**
- Create: `tests/assets/test_csx_real.cpp`
- Modify: `tests/assets/CMakeLists.txt`

**Interfaces:**
- Consumes: `GameVfs`, `PakArchive`, `decode_csx`.
- Produces: corpus fixture counts + примеры → `transparent_index`.

- [ ] **Step 1: Написать real-тест**

`tests/assets/test_csx_real.cpp`:

```cpp
#include "gl/assets/csx.hpp"
#include "gl/assets/vfs.hpp"
#include <cctype>
#include <cstdlib>
#include <doctest/doctest.h>
#include <string>
#include <string_view>

using namespace gl::assets;

namespace {
bool game_dir_available() { return std::getenv("GL_GAME_DIR") != nullptr; }

std::uint32_t u32le(const Bytes& b, std::size_t o) {
    return static_cast<std::uint32_t>(b[o]) |
           (static_cast<std::uint32_t>(b[o + 1]) << 8) |
           (static_cast<std::uint32_t>(b[o + 2]) << 16) |
           (static_cast<std::uint32_t>(b[o + 3]) << 24);
}

std::string lower_extension(std::string_view name) {
    const std::size_t slash = name.find_last_of("/\\");
    const std::size_t dot = name.find_last_of('.');
    if (dot == std::string_view::npos || (slash != std::string_view::npos && dot < slash))
        return {};
    std::string ext(name.substr(dot));
    for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return ext;
}
} // namespace

TEST_CASE("real data: CSX transparent index matches the original rule" *
          doctest::skip(!game_dir_available())) {
    const char* dir = std::getenv("GL_GAME_DIR");
    REQUIRE(dir != nullptr);
    auto vfs = GameVfs::mount(dir);
    REQUIRE(vfs.has_value());

    std::size_t total = 0;
    std::size_t absent = 0;
    std::size_t duplicates = 0;
    for (const auto& info : vfs->archives()) {
        const PakArchive* archive = vfs->archive(info.name);
        REQUIRE(archive != nullptr);
        for (const auto& entry : archive->entries()) {
            if (lower_extension(entry.name) != ".csx") continue;
            auto data = archive->read(entry);
            REQUIRE(data.has_value());
            if (data.value().empty()) continue;
            REQUIRE(data->size() >= 8);
            const std::uint32_t count = u32le(data.value(), 0);
            if (count == 0 || count > 256) continue;
            const std::uint32_t tc = u32le(data.value(), 4);
            std::size_t matches = 0;
            std::size_t first = 0;
            for (std::uint32_t i = 0; i < count; ++i) {
                if (u32le(data.value(), 8 + 4 * static_cast<std::size_t>(i)) == tc) {
                    if (matches == 0) first = i;
                    ++matches;
                }
            }
            ++total;
            if (matches == 0) ++absent;
            if (matches > 1) {
                ++duplicates;
                auto img = decode_csx(data.value());
                REQUIRE(img.has_value());
                CHECK(img->transparent_index == first);
            }
        }
    }
    MESSAGE("csx total=" << total << " absent=" << absent << " duplicates=" << duplicates);
    CHECK(total == 19704);
    CHECK(absent == 252);
    CHECK(duplicates == 5);
}

TEST_CASE("real data: CSX samples use transparent index zero on a miss" *
          doctest::skip(!game_dir_available())) {
    const char* dir = std::getenv("GL_GAME_DIR");
    REQUIRE(dir != nullptr);
    auto vfs = GameVfs::mount(dir);
    REQUIRE(vfs.has_value());
    const char* paths[] = {
        "engineres/gpanel/anim/bar_ap.csx",
        "engineres/interface/console_fon.csx",
        "levels/pack/l10_1/bitmaps/minimap.csx",
        "levels/pack/l10_1/bitmaps/static/static_0.csx",
    };
    for (const char* path : paths) {
        auto data = vfs->read(path);
        REQUIRE_MESSAGE(data.has_value(), path);
        auto img = decode_csx(data.value());
        REQUIRE_MESSAGE(img.has_value(), path);
        CHECK_MESSAGE(img->transparent_index == 0, path);
    }
}
```

Включить `<cctype>` и `<string>` в начало файла (уже указаны в сниппете).

- [ ] **Step 2: Зарегистрировать в CMake**

`tests/assets/CMakeLists.txt`, в `gl_assets_real_tests` добавить
`test_csx_real.cpp`.

- [ ] **Step 3: Собрать и прогнать**

```powershell
$env:PATH="I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin;I:\goldenland2dec\.local\toolchains\ninja;I:\goldenland2dec\.local\toolchains\cmake\cmake-4.4.4-windows-x86_64\bin;$env:PATH"
$env:GL_GAME_DIR="I:\Games\Златогорье-2"
cmake --build build --target gl_assets_real_tests
build\bin\gl_assets_real_tests.exe --test-case="*CSX transparent*,*CSX samples*" --success
```

Expected: `csx total=19704 absent=252 duplicates=5`, оба теста PASS.
Если counts отличаются — не ослаблять: записать фактические, проверить
sweep и скорректировать фикстуру с объяснением.

- [ ] **Step 4: Коммит**

```powershell
git add tests/assets/test_csx_real.cpp tests/assets/CMakeLists.txt
git commit -m "test: pin CSX transparent-index corpus (P0-7 repro)"
```

---

### Task 3: Closure — docs, matrix, STATUS, D-139, full ctest

**Files:**
- Modify: `docs/research/parity-audit-p0-p1-2026-12-13.md`
- Modify: `docs/research/parity-matrix.md`
- Modify: `docs/STATUS.md`
- Modify: `docs/DECISIONS.md`

**Interfaces:**
- Consumes: Tasks 1–2.
- Produces: P0-7 verified, P0-7-repro (CSX) closed, D-139.

- [ ] **Step 1: Research P0-7 — fixed note**

В `docs/research/parity-audit-p0-p1-2026-12-13.md` §3 (P0-7) добавить:
`Fixed 2026-12-13 (D-139): transparent_index = ascending first full-u32
match, 0 on miss; counts pinned by tests/assets/test_csx_real.cpp
(total=19704, absent=252, duplicates=5). Pre-fix differential 257/203 is
now structurally 0.` Residual: ctor zero-init оригинала unverified; порт
явно 0.

- [ ] **Step 2: Matrix**

P0-7: `verified` (implementation `csx.cpp`, tests `test_csx.cpp` +
`test_csx_real.cpp`, D-139); убрать противоречие из gap.

- [ ] **Step 3: STATUS**

- Закрыть строку P0-7 в backlog (перенести/пометить `closed 2026-12-13,
  D-139`).
- `P0-7-repro`: CSX-часть закрыта (`test_csx_real.cpp`); переименовать/
  заменить на `P1-10-repro` (loader/asset sweep 247/175) с acceptance =
  committed test.
- Добавить секцию `## P0-7 — CSX transparency fix (completed 2026-12-13)`
  с fix, тестами, residual, manual visual gate (пользователь: alpha на
  minimap/panel/static/font).

- [ ] **Step 4: D-139**

```markdown
| D-139 | 2026-12-13 | P0-7 CSX transparency: the Client CSX loader (`0x12006cb4`) scans the palette ascending and stores the first full-u32 match in `[obj+0xc2]`; on a miss it does not write (fresh object = 0). The port now uses the same rule (removed the `transparent_bgr & 0xFF` fallback and highest-duplicate scan). Corpus pinned by `test_csx_real.cpp`: 19704 non-empty CSX, 252 with the color absent (now index 0), 5 with duplicate entries (now first index). The pre-fix 257 index / 203 RGBA differences are structurally eliminated. P0-7 closed; P0-7-repro CSX part closed. | Binary evidence `0x12006cb4`; fixes visible alpha on minimap/panel/static/font. Residual: original ctor zero-init unverified; port sets 0 explicitly (matches the 252 observed files). |
```

- [ ] **Step 5: Собрать всё и полный ctest**

```powershell
$env:PATH="I:\goldenland2dec\.local\toolchains\llvm-mingw-20261006-ucrt-x86_64\bin;I:\goldenland2dec\.local\toolchains\ninja;I:\goldenland2dec\.local\toolchains\cmake\cmake-4.4.4-windows-x86_64\bin;$env:PATH"
$env:GL_GAME_DIR="I:\Games\Златогорье-2"
cmake --build build
ctest --test-dir build --output-on-failure
```

Expected: все зелёные (23/23; реальное время записать в STATUS). Закрыть
`glgame.exe` перед build. Если падает — не ослаблять, записать.

- [ ] **Step 6: Encoding и коммит**

```powershell
foreach ($p in 'docs\research\parity-audit-p0-p1-2026-12-13.md','docs\research\parity-matrix.md','docs\STATUS.md','docs\DECISIONS.md') {
  $b=[IO.File]::ReadAllBytes($p); "$p nul=$((($b|?{$_ -eq 0}).Count)) bom=$($b.Length -ge 3 -and $b[0] -eq 0xEF -and $b[1] -eq 0xBB -and $b[2] -eq 0xBF)"
}
git add docs/research/parity-audit-p0-p1-2026-12-13.md docs/research/parity-matrix.md docs/STATUS.md docs/DECISIONS.md
git commit -m "docs: close P0-7 CSX transparency and repro"
```

---

## Self-Review (выполнено автором плана)

- **Spec coverage:** fix → Task 1; repro → Task 2; docs/closure/ctest →
  Task 3.
- **Placeholders:** нет; conditional «если counts отличаются» задан с
  требованием объяснить, не ослабить.
- **Type consistency:** `transparent_index` (`uint32`), `palette_bgr`
  (`vector<uint32>`), `first` (`size_t`); тесты используют существующий
  `make_csx_with_transparent`.
- **Risk:** ctor zero-init residual фиксируется в D-139/STATUS.
