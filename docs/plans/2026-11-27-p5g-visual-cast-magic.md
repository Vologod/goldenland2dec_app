# P5g — Visual LE_CastMagic Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Implement the script native `LE_CastMagic` so `vis_light`, `vis_gods`, `vis_elementals`, `vis_dark` spawn an EF_MAGIC visual at `(x, y)` and render original back/front CSX animations from a generic 97/97 `.mdf` parser.

**Architecture:** `assets::parse_mdf` decodes the `MDF ` container into `MdfFile` (timeline + 5 blocks of records). `game::MagicCatalog` caches definitions loaded from the VFS; `game::MagicRuntime` owns active visual effects; `game::magic_draws` is pure frame/layer math. `LevelScreen` loads CSX sheets and draws block 2 before persons and block 3 after persons. The script native calls `NativeServices::magic.cast`.

**Tech Stack:** C++20, CMake ≥ 3.20 + Ninja, SDL2 (only `app`/`tools`), doctest, miniz, stb_image, existing `gl_assets`/`gl_game`/`gl_script`/`gl_app`.

## Global Constraints

- Layers only go down: `platform → app → game/render/ui/audio → script/core → assets`. `assets` is SDL-free; SDL only in `platform/app/render/ui/tools`.
- `assets` may depend only on the standard library + miniz/stb; no SDL.
- cp1251/ASCII data is converted to UTF-8 at the API boundary; virtual paths are normalized with `gl::assets::normalize_virtual_path`.
- No comments in code unless necessary. Types `PascalCase`, functions/variables `snake_case`, files `snake_case`.
- TDD: write the failing test, run it, implement, run again. No test thresholds weakened.
- Original behaviour is the oracle: `docs/research/p5g-visual-cast-magic.md`, spec `docs/specs/2026-11-27-p5g-visual-cast-magic-design.md`, decision **D-118**.
- **Do not commit** unless the user explicitly asks (AGENTS.md). The “Checkpoint” step only reports `git status`; it does not run `git commit`.
- Toolchain (required in this session before build/test):
  ```powershell
  $tools="I:\goldenland2dec\.local\toolchains"
  $env:PATH="$tools\llvm-mingw-20261006-ucrt-x86_64\bin;$tools\ninja;$tools\cmake\cmake-4.4.4-windows-x86_64\bin;$env:PATH"
  $env:GL_GAME_DIR="I:\Games\Златогорье-2"
  ```
- Real tests skip with exit 77 when `GL_GAME_DIR` is unset.

## File Structure

- `src/assets/include/gl/assets/mdf.hpp`, `src/assets/src/mdf.cpp` — SDL-free `MDF ` container parser (`MdfFile`, `MdfRecord`, `MdfKey`).
- `src/game/include/gl/game/magic_view.hpp`, `src/game/src/magic_view.cpp` — pure frame/layer math (`magic_draws`): no SDL, no VFS.
- `src/game/include/gl/game/magic_runtime.hpp`, `src/game/src/magic_runtime.cpp` — definition cache (`MagicCatalog`) and active effects (`MagicRuntime`).
- `src/script/include/gl/script/native_registry.hpp`, `src/script/src/native_registry.cpp` — `MagicAccess` and the `LE_CastMagic` handler.
- `src/app/include/gl/app/level_screen.hpp`, `src/app/src/level_screen.cpp` — `cast_magic`, CSX sheet loading, block 2/3 draw passes.
- `tools/glgame/main.cpp` — `--cast-magic`, dialog-service wiring, spawn after level load.
- `tools/glscript/main.cpp` — magic-service logging for script runs.
- `tests/assets/test_mdf.cpp`, `tests/assets/test_mdf_real.cpp` — parser units + 97/97 real data.
- `tests/game/test_magic_view.cpp`, `tests/game/test_magic_runtime.cpp` — frame math, catalog/runtime, real definitions.
- `tests/script/test_magic_native.cpp`, `tests/script/test_real_cast_magic.cpp` — native dispatch, VM E2E, real call sites.
- `tests/app/test_glgame_screenshot.cpp` — `--cast-magic` screenshot comparison.

---

### Task 1: MDF parser in `assets`

**Files:**
- Create: `src/assets/include/gl/assets/mdf.hpp`
- Create: `src/assets/src/mdf.cpp`
- Modify: `CMakeLists.txt` (add `src/assets/src/mdf.cpp` to `gl_assets`)
- Create: `tests/assets/test_mdf.cpp`
- Create: `tests/assets/test_mdf_real.cpp`
- Modify: `tests/assets/CMakeLists.txt`

**Interfaces:**
- Produces:
  ```cpp
  namespace gl::assets {
  struct MdfKey {
      std::array<std::uint32_t, 10> words{};
      std::uint32_t word(std::size_t byte_offset) const;
      float f32(std::size_t byte_offset) const;
  };
  struct MdfRecord {
      std::int32_t offset_x = 0, offset_y = 0;
      std::uint32_t frame_count = 0, field_0c = 0, field_10 = 0, field_14 = 0;
      std::uint32_t duration_ms = 0;
      std::string startsprite, sprite;
      std::vector<MdfKey> keys;
  };
  struct MdfFile {
      std::uint32_t timeline_ms = 0;
      std::array<std::vector<MdfRecord>, 5> blocks;
  };
  Result<MdfFile> parse_mdf(std::span<const std::uint8_t> data);
  }
  ```
- Consumes: `ByteReader`, `cp1251_to_utf8`, `Result`/`ErrorCode`.

- [ ] **Step 1: Write the failing unit test**

Create `tests/assets/test_mdf.cpp`:

```cpp
#include "gl/assets/mdf.hpp"
#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

using namespace gl::assets;

namespace {
constexpr std::array<std::size_t, 7> kHeaderOrder{2, 0, 1, 3, 4, 5, 6};
constexpr std::array<std::size_t, 10> kKeyOrder{2, 3, 5, 9, 6, 1, 4, 7, 8, 0};

void put_u32(std::vector<std::uint8_t>& out, std::uint32_t value) {
    for (int i = 0; i < 4; ++i)
        out.push_back(static_cast<std::uint8_t>((value >> (8 * i)) & 0xFF));
}

void put_string(std::vector<std::uint8_t>& out, std::string_view text) {
    put_u32(out, static_cast<std::uint32_t>(text.size()));
    out.insert(out.end(), text.begin(), text.end());
}

std::uint32_t float_bits(float value) {
    std::uint32_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    return bits;
}

struct RecordSpec {
    std::array<std::uint32_t, 7> header{};
    std::string startsprite;
    std::string sprite;
    std::vector<std::array<std::uint32_t, 10>> keys;
};

std::vector<std::uint8_t> make_mdf(std::uint32_t timeline,
                                   const std::array<std::vector<RecordSpec>, 5>& blocks,
                                   std::uint32_t trailer = 1) {
    std::vector<std::uint8_t> out;
    out.insert(out.end(), {'M', 'D', 'F', ' '});
    put_u32(out, timeline);
    for (const auto& block : blocks) {
        put_u32(out, static_cast<std::uint32_t>(block.size()));
        for (const auto& record : block) {
            for (std::size_t slot = 0; slot < kHeaderOrder.size(); ++slot)
                put_u32(out, record.header[kHeaderOrder[slot]]);
            put_string(out, record.startsprite);
            put_string(out, record.sprite);
            put_u32(out, static_cast<std::uint32_t>(record.keys.size()));
            for (const auto& key : record.keys)
                for (std::size_t slot = 0; slot < kKeyOrder.size(); ++slot)
                    put_u32(out, key[kKeyOrder[slot]]);
        }
    }
    put_u32(out, trailer);
    return out;
}

RecordSpec sample_record() {
    RecordSpec record;
    record.header = {100, 200, 14, 3, 4, 5, 1000};
    record.startsprite = "start\\a.csx";
    record.sprite = "visualization\\light_f.csx";
    record.keys.resize(2);
    record.keys[0][0x04 / 4] = float_bits(76.92308f);
    record.keys[0][0x14 / 4] = 128;
    record.keys[1][0x00 / 4] = 1000;
    record.keys[1][0x24 / 4] = 13;
    return record;
}
} // namespace

TEST_CASE("mdf: parses timeline, blocks, strings, and keys") {
    std::array<std::vector<RecordSpec>, 5> blocks;
    blocks[2].push_back(sample_record());
    auto parsed = parse_mdf(make_mdf(1000, blocks));
    REQUIRE(parsed.has_value());
    CHECK(parsed->timeline_ms == 1000);
    REQUIRE(parsed->blocks[2].size() == 1);
    CHECK(parsed->blocks[0].empty());
    const MdfRecord& record = parsed->blocks[2][0];
    CHECK(record.offset_x == 100);
    CHECK(record.offset_y == 200);
    CHECK(record.frame_count == 14);
    CHECK(record.field_0c == 3);
    CHECK(record.field_10 == 4);
    CHECK(record.field_14 == 5);
    CHECK(record.duration_ms == 1000);
    CHECK(record.startsprite == "start\\a.csx");
    CHECK(record.sprite == "visualization\\light_f.csx");
    REQUIRE(record.keys.size() == 2);
    CHECK(record.keys[0].f32(0x04) == doctest::Approx(76.92308f));
    CHECK(record.keys[0].word(0x14) == 128);
    CHECK(record.keys[1].word(0x00) == 1000);
    CHECK(record.keys[1].word(0x24) == 13);
}

TEST_CASE("mdf: converts cp1251 sprite names to utf-8") {
    std::array<std::vector<RecordSpec>, 5> blocks;
    RecordSpec record = sample_record();
    record.sprite = std::string("\xC0", 1);
    blocks[3].push_back(record);
    auto parsed = parse_mdf(make_mdf(1, blocks));
    REQUIRE(parsed.has_value());
    CHECK(parsed->blocks[3][0].sprite == "\xD0\x90");
}

TEST_CASE("mdf: rejects malformed files") {
    std::array<std::vector<RecordSpec>, 5> blocks;
    blocks[2].push_back(sample_record());
    const std::vector<std::uint8_t> good = make_mdf(1000, blocks);

    SUBCASE("bad magic") {
        auto bytes = good;
        bytes[0] = 'X';
        CHECK_FALSE(parse_mdf(bytes).has_value());
    }
    SUBCASE("too many records") {
        auto too_many = blocks;
        too_many[0].assign(6, sample_record());
        auto result = parse_mdf(make_mdf(1, too_many));
        REQUIRE_FALSE(result.has_value());
        CHECK(result.error().code == gl::ErrorCode::format);
    }
    SUBCASE("missing trailer") {
        auto bytes = good;
        bytes.resize(bytes.size() - 4);
        CHECK_FALSE(parse_mdf(bytes).has_value());
    }
    SUBCASE("bad trailer") {
        auto bytes = good;
        bytes.back() = 2;
        CHECK_FALSE(parse_mdf(bytes).has_value());
    }
    SUBCASE("trailing bytes") {
        auto bytes = good;
        bytes.push_back(0);
        CHECK_FALSE(parse_mdf(bytes).has_value());
    }
    SUBCASE("truncated") {
        auto bytes = good;
        bytes.resize(bytes.size() / 2);
        CHECK_FALSE(parse_mdf(bytes).has_value());
    }
}

TEST_CASE("mdf: rejects an oversized key count") {
    std::vector<std::uint8_t> bytes;
    bytes.insert(bytes.end(), {'M', 'D', 'F', ' '});
    put_u32(bytes, 1);
    put_u32(bytes, 1);
    for (int i = 0; i < 7; ++i) put_u32(bytes, 0);
    put_string(bytes, "");
    put_string(bytes, "");
    put_u32(bytes, 0xFFFFFFFFu);
    auto result = parse_mdf(bytes);
    REQUIRE_FALSE(result.has_value());
    CHECK(result.error().code == gl::ErrorCode::format);
}
```

- [ ] **Step 2: Register the test and run it to verify it fails**

Modify `tests/assets/CMakeLists.txt`: add `test_mdf.cpp` to `gl_assets_tests` and `test_mdf_real.cpp` to `gl_assets_real_tests` (the real file is created in Step 6; create an empty placeholder now if the CMake step runs before Step 6).

```powershell
cmake --build build
build\bin\gl_assets_tests.exe --test-case="*mdf*"
```

Expected: build fails with `gl/assets/mdf.hpp: No such file or directory`.

- [ ] **Step 3: Write the header**

Create `src/assets/include/gl/assets/mdf.hpp`:

```cpp
#pragma once
#include "gl/assets/result.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace gl::assets {
struct MdfKey {
    std::array<std::uint32_t, 10> words{};
    [[nodiscard]] std::uint32_t word(std::size_t byte_offset) const;
    [[nodiscard]] float f32(std::size_t byte_offset) const;
};

struct MdfRecord {
    std::int32_t offset_x = 0;
    std::int32_t offset_y = 0;
    std::uint32_t frame_count = 0;
    std::uint32_t field_0c = 0;
    std::uint32_t field_10 = 0;
    std::uint32_t field_14 = 0;
    std::uint32_t duration_ms = 0;
    std::string startsprite;
    std::string sprite;
    std::vector<MdfKey> keys;
};

struct MdfFile {
    std::uint32_t timeline_ms = 0;
    std::array<std::vector<MdfRecord>, 5> blocks;
};

Result<MdfFile> parse_mdf(std::span<const std::uint8_t> data);
} // namespace gl::assets
```

- [ ] **Step 4: Write the parser**

Create `src/assets/src/mdf.cpp`:

```cpp
#include "gl/assets/mdf.hpp"
#include "gl/assets/byte_reader.hpp"
#include "gl/assets/cp1251.hpp"

#include <array>
#include <cstring>
#include <utility>

namespace gl::assets {
namespace {
constexpr std::size_t kMaxRecordsPerBlock = 5;
constexpr std::size_t kKeyWords = 10;
constexpr std::array<std::size_t, 7> kHeaderOrder{2, 0, 1, 3, 4, 5, 6};
constexpr std::array<std::size_t, 10> kKeyOrder{2, 3, 5, 9, 6, 1, 4, 7, 8, 0};
constexpr std::uint32_t kTrailer = 1;

Result<std::string> read_string(ByteReader& reader) {
    std::uint32_t length = 0;
    if (!reader.read_u32le(length))
        return Error{ErrorCode::format, "truncated mdf string length"};
    if (length > reader.remaining().size())
        return Error{ErrorCode::format, "mdf string exceeds file"};
    std::span<const std::uint8_t> bytes;
    if (!reader.read_bytes(length, bytes))
        return Error{ErrorCode::format, "truncated mdf string"};
    return cp1251_to_utf8(bytes);
}
} // namespace

std::uint32_t MdfKey::word(std::size_t byte_offset) const {
    const std::size_t index = byte_offset / 4;
    return index < words.size() ? words[index] : 0;
}

float MdfKey::f32(std::size_t byte_offset) const {
    const std::uint32_t bits = word(byte_offset);
    float value = 0.0f;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}

Result<MdfFile> parse_mdf(std::span<const std::uint8_t> data) {
    ByteReader reader(data);
    std::span<const std::uint8_t> magic;
    if (!reader.read_bytes(4, magic))
        return Error{ErrorCode::format, "truncated mdf magic"};
    if (std::memcmp(magic.data(), "MDF ", 4) != 0)
        return Error{ErrorCode::format, "bad MDF magic"};

    MdfFile file;
    if (!reader.read_u32le(file.timeline_ms))
        return Error{ErrorCode::format, "truncated mdf timeline"};

    for (auto& block : file.blocks) {
        std::uint32_t count = 0;
        if (!reader.read_u32le(count))
            return Error{ErrorCode::format, "truncated mdf block count"};
        if (count > kMaxRecordsPerBlock)
            return Error{ErrorCode::format, "mdf block count exceeds 5"};
        block.reserve(count);
        for (std::uint32_t i = 0; i < count; ++i) {
            MdfRecord record;
            std::array<std::uint32_t, 7> header{};
            for (std::size_t slot = 0; slot < kHeaderOrder.size(); ++slot) {
                if (!reader.read_u32le(header[kHeaderOrder[slot]]))
                    return Error{ErrorCode::format, "truncated mdf record header"};
            }
            record.offset_x = static_cast<std::int32_t>(header[0]);
            record.offset_y = static_cast<std::int32_t>(header[1]);
            record.frame_count = header[2];
            record.field_0c = header[3];
            record.field_10 = header[4];
            record.field_14 = header[5];
            record.duration_ms = header[6];

            auto startsprite = read_string(reader);
            if (!startsprite) return startsprite.error();
            auto sprite = read_string(reader);
            if (!sprite) return sprite.error();
            record.startsprite = std::move(startsprite.value());
            record.sprite = std::move(sprite.value());

            std::uint32_t key_count = 0;
            if (!reader.read_u32le(key_count))
                return Error{ErrorCode::format, "truncated mdf key count"};
            const std::size_t remaining_words = reader.remaining().size() / 4;
            if (key_count > remaining_words / kKeyWords)
                return Error{ErrorCode::format, "mdf key count exceeds file"};
            record.keys.resize(key_count);
            for (MdfKey& key : record.keys) {
                for (std::size_t slot = 0; slot < kKeyOrder.size(); ++slot) {
                    if (!reader.read_u32le(key.words[kKeyOrder[slot]]))
                        return Error{ErrorCode::format, "truncated mdf key"};
                }
            }
            block.push_back(std::move(record));
        }
    }

    std::uint32_t trailer = 0;
    if (!reader.read_u32le(trailer))
        return Error{ErrorCode::format, "missing mdf trailer"};
    if (trailer != kTrailer)
        return Error{ErrorCode::format, "bad mdf trailer"};
    if (!reader.at_end())
        return Error{ErrorCode::format, "trailing mdf bytes"};
    return file;
}
} // namespace gl::assets
```

- [ ] **Step 5: Register the source and run the unit test**

Modify `CMakeLists.txt` inside the `gl_assets` target list: add `src/assets/src/mdf.cpp` next to `src/assets/src/csx_frames.cpp`.

```powershell
cmake --build build
build\bin\gl_assets_tests.exe --test-case="*mdf*"
```

Expected: PASS (5 cases; the exact assertion count may vary).

- [ ] **Step 6: Write the real-data test**

Create `tests/assets/test_mdf_real.cpp`:

```cpp
#include "gl/assets/cp1251.hpp"
#include "gl/assets/mdf.hpp"
#include "gl/assets/vfs.hpp"

#include <array>
#include <cstdlib>
#include <doctest/doctest.h>
#include <string>
#include <string_view>

using namespace gl::assets;

namespace {
bool game_dir_available() { return std::getenv("GL_GAME_DIR") != nullptr; }

bool is_mdf(std::string_view path) {
    return path.rfind("magic/", 0) == 0 && path.size() > 4 &&
           path.substr(path.size() - 4) == ".mdf";
}

const MdfRecord* record_at(const MdfFile& file, std::size_t block, std::size_t index) {
    if (block >= file.blocks.size() || index >= file.blocks[block].size()) return nullptr;
    return &file.blocks[block][index];
}
} // namespace

TEST_CASE("mdf real: parses every magic.pak definition" *
          doctest::skip(!game_dir_available())) {
    const char* dir = std::getenv("GL_GAME_DIR");
    REQUIRE(dir != nullptr);
    auto vfs = GameVfs::mount(dir);
    REQUIRE(vfs.has_value());

    std::size_t count = 0;
    for (const VfsEntry& entry : vfs->list()) {
        const std::string path = normalize_virtual_path(entry.path);
        if (!is_mdf(path)) continue;
        auto data = vfs->read(path);
        REQUIRE(data.has_value());
        auto file = parse_mdf(data.value());
        INFO(path);
        REQUIRE(file.has_value());
        CHECK(file->timeline_ms > 0);
        for (const auto& block : file->blocks) {
            CHECK(block.size() <= 5);
            for (const MdfRecord& record : block) {
                CHECK(record.frame_count > 0);
                if (!record.sprite.empty()) {
                    const std::string sprite =
                        "magic/bitmap/" + normalize_virtual_path(record.sprite);
                    CHECK_MESSAGE(vfs->exists(sprite), sprite);
                }
            }
        }
        ++count;
    }
    CHECK(count == 97);
}

TEST_CASE("mdf real: vis records match the extracted format" *
          doctest::skip(!game_dir_available())) {
    const char* dir = std::getenv("GL_GAME_DIR");
    REQUIRE(dir != nullptr);
    auto vfs = GameVfs::mount(dir);
    REQUIRE(vfs.has_value());

    struct Expect {
        const char* name;
        std::uint32_t timeline;
        std::array<std::size_t, 5> blocks;
        std::size_t back_records;
        std::size_t front_records;
    };
    const Expect expected[] = {
        {"vis_light", 1000, {0, 0, 1, 1, 0}, 1, 1},
        {"vis_gods", 900, {0, 0, 1, 1, 0}, 1, 1},
        {"vis_elementals", 910, {0, 0, 1, 1, 0}, 1, 1},
        {"vis_dark", 1150, {0, 0, 1, 2, 0}, 1, 2},
    };

    for (const Expect& item : expected) {
        const std::string path = std::string("magic/") + item.name + ".mdf";
        auto data = vfs->read(path);
        REQUIRE(data.has_value());
        auto file = parse_mdf(data.value());
        INFO(item.name);
        REQUIRE(file.has_value());
        CHECK(file->timeline_ms == item.timeline);
        for (std::size_t i = 0; i < 5; ++i)
            CHECK(file->blocks[i].size() == item.blocks[i]);
        CHECK(file->blocks[2].size() == item.back_records);
        CHECK(file->blocks[3].size() == item.front_records);
    }

    auto light = parse_mdf(vfs->read("magic/vis_light.mdf").value());
    REQUIRE(light.has_value());
    const MdfRecord* back = record_at(light.value(), 2, 0);
    REQUIRE(back != nullptr);
    CHECK(back->sprite == "visualization\\light_b.csx");
    CHECK(back->frame_count == 14);
    CHECK(back->duration_ms == 1000);
    CHECK(back->offset_x == 0);
    CHECK(back->offset_y == -10);
    REQUIRE(back->keys.size() == 2);
    CHECK(back->keys[0].f32(0x04) == doctest::Approx(76.92308f));
    CHECK(back->keys[0].word(0x14) == 128);
    CHECK(back->keys[1].word(0x24) == 13);

    auto dark = parse_mdf(vfs->read("magic/vis_dark.mdf").value());
    REQUIRE(dark.has_value());
    const MdfRecord* effect = record_at(dark.value(), 3, 0);
    REQUIRE(effect != nullptr);
    CHECK(effect->sprite == "visualization\\dark_f_effect.csx");
    CHECK(effect->frame_count == 18);
    CHECK(effect->duration_ms == 1150);
    CHECK(effect->offset_x == -12);
    CHECK(effect->offset_y == -95);
    CHECK(effect->keys[0].f32(0x04) == doctest::Approx(50.0f));
    CHECK(effect->keys[0].word(0x14) == 256);
}
```

- [ ] **Step 7: Build and run the real parser test**

```powershell
cmake --build build
build\bin\gl_assets_real_tests.exe --test-case="*mdf*"
```

Expected: PASS; `mdf real: parses every magic.pak definition` counts 97.

- [ ] **Step 8: Checkpoint**

```powershell
git status --short
```

Expected: only the Task 1 files. Do not commit.

---

### Task 2: Magic catalog, runtime, and frame math

**Files:**
- Create: `src/game/include/gl/game/magic_view.hpp`
- Create: `src/game/src/magic_view.cpp`
- Create: `src/game/include/gl/game/magic_runtime.hpp`
- Create: `src/game/src/magic_runtime.cpp`
- Modify: `src/game/CMakeLists.txt`
- Create: `tests/game/test_magic_view.cpp`
- Create: `tests/game/test_magic_runtime.cpp`
- Modify: `tests/game/CMakeLists.txt`

**Interfaces:**
- Consumes: `assets::MdfFile`/`MdfRecord`/`MdfKey`, `assets::GameVfs`, `assets::Bytes`, `Result`.
- Produces:
  ```cpp
  namespace gl::game {
  struct MagicDraw {
      int layer = 0;
      const gl::assets::MdfRecord* record = nullptr;
      std::string sprite;
      std::int32_t world_x = 0, world_y = 0;
      std::uint32_t frame = 0;
      std::uint8_t opacity = 255;
  };
  std::vector<MagicDraw> magic_draws(const gl::assets::MdfFile& def, std::int32_t x,
                                     std::int32_t y, std::uint64_t elapsed_ms);

  constexpr std::uint64_t kMagicPostTimelineMs = 3000;
  struct ActiveMagic { std::string name; std::int32_t x, y; std::uint64_t start_ms;
                       const gl::assets::MdfFile* def; };
  class MagicCatalog {
    public:
      using Loader = std::function<gl::Result<gl::assets::Bytes>(std::string_view)>;
      explicit MagicCatalog(Loader loader = {});
      gl::Result<const gl::assets::MdfFile*> load(std::string_view name);
      void clear();
    private:
      Loader loader_;
      std::map<std::string, gl::assets::MdfFile, std::less<>> cache_;
  };
  class MagicRuntime {
    public:
      void set_catalog(MagicCatalog* catalog);
      gl::Result<void> spawn(std::string_view name, std::int32_t x, std::int32_t y,
                             std::uint64_t now_ms);
      void update(std::uint64_t now_ms);
      std::span<const ActiveMagic> active() const;
      void clear();
    private:
      MagicCatalog* catalog_ = nullptr;
      std::vector<ActiveMagic> active_;
  };
  }
  ```

- [ ] **Step 1: Write the failing frame-math test**

Create `tests/game/test_magic_view.cpp`:

```cpp
#include "gl/game/magic_view.hpp"
#include <doctest/doctest.h>

#include <cstring>
#include <string>
#include <utility>

namespace {
std::uint32_t float_bits(float value) {
    std::uint32_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    return bits;
}

gl::assets::MdfRecord make_record(std::string sprite, std::uint32_t frame_count,
                                  std::int32_t offset_x, std::int32_t offset_y,
                                  std::uint32_t play_frames, float delay,
                                  std::uint32_t opacity) {
    gl::assets::MdfRecord record;
    record.sprite = std::move(sprite);
    record.frame_count = frame_count;
    record.offset_x = offset_x;
    record.offset_y = offset_y;
    record.duration_ms = 1000;
    record.keys.resize(2);
    record.keys[0].words[0x04 / 4] = float_bits(delay);
    record.keys[0].words[0x14 / 4] = opacity;
    record.keys[1].words[0x24 / 4] = play_frames;
    return record;
}
} // namespace

TEST_CASE("magic view: block 2 is back and block 3 is front") {
    gl::assets::MdfFile def;
    def.blocks[2].push_back(make_record("b.csx", 14, 0, 0, 13, 76.92308f, 128));
    def.blocks[3].push_back(make_record("f.csx", 14, 0, 0, 13, 76.92308f, 128));
    const auto draws = gl::game::magic_draws(def, 100, 200, 0);
    REQUIRE(draws.size() == 2);
    CHECK(draws[0].layer == 2);
    CHECK(draws[0].sprite == "b.csx");
    CHECK(draws[1].layer == 3);
    CHECK(draws[1].sprite == "f.csx");
}

TEST_CASE("magic view: frame index follows the original timing") {
    gl::assets::MdfFile def;
    def.blocks[2].push_back(make_record("b.csx", 14, -8, -14, 13, 76.92308f, 128));
    const auto at_zero = gl::game::magic_draws(def, 100, 200, 0);
    REQUIRE(at_zero.size() == 1);
    CHECK(at_zero[0].frame == 1);
    CHECK(at_zero[0].world_x == 92);
    CHECK(at_zero[0].world_y == 186);
    CHECK(at_zero[0].opacity == 128);

    const auto at_two = gl::game::magic_draws(def, 100, 200, 200);
    REQUIRE(at_two.size() == 1);
    CHECK(at_two[0].frame == 3);

    const auto before_end = gl::game::magic_draws(def, 100, 200, 999);
    REQUIRE(before_end.size() == 1);
    CHECK(before_end[0].frame == 13);

    CHECK(gl::game::magic_draws(def, 100, 200, 1000).empty());
    CHECK(gl::game::magic_draws(def, 100, 200, 100000).empty());
}

TEST_CASE("magic view: clips opacity to 255") {
    gl::assets::MdfFile def;
    def.blocks[3].push_back(make_record("f.csx", 18, 0, 0, 17, 50.0f, 256));
    const auto draws = gl::game::magic_draws(def, 0, 0, 0);
    REQUIRE(draws.size() == 1);
    CHECK(draws[0].opacity == 255);
}

TEST_CASE("magic view: skips records without timing keys or sprite") {
    gl::assets::MdfFile def;
    auto empty = make_record("", 14, 0, 0, 13, 76.92308f, 128);
    def.blocks[2].push_back(empty);
    auto no_keys = make_record("b.csx", 14, 0, 0, 13, 76.92308f, 128);
    no_keys.keys.resize(1);
    def.blocks[2].push_back(no_keys);
    auto bad_delay = make_record("b.csx", 14, 0, 0, 13, 0.0f, 128);
    def.blocks[2].push_back(bad_delay);
    CHECK(gl::game::magic_draws(def, 0, 0, 0).empty());
}
```

- [ ] **Step 2: Register and run to verify it fails**

Modify `tests/game/CMakeLists.txt`: add `test_magic_view.cpp` and `test_magic_runtime.cpp` to `gl_game_tests`.

```powershell
cmake --build build
build\bin\gl_game_tests.exe --test-case="*magic view*"
```

Expected: build fails with `gl/game/magic_view.hpp: No such file or directory`.

- [ ] **Step 3: Write `magic_view`**

Create `src/game/include/gl/game/magic_view.hpp`:

```cpp
#pragma once
#include "gl/assets/mdf.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace gl::game {
struct MagicDraw {
    int layer = 0;
    const gl::assets::MdfRecord* record = nullptr;
    std::string sprite;
    std::int32_t world_x = 0;
    std::int32_t world_y = 0;
    std::uint32_t frame = 0;
    std::uint8_t opacity = 255;
};

std::vector<MagicDraw> magic_draws(const gl::assets::MdfFile& def, std::int32_t x,
                                   std::int32_t y, std::uint64_t elapsed_ms);
} // namespace gl::game
```

Create `src/game/src/magic_view.cpp`:

```cpp
#include "gl/game/magic_view.hpp"

#include <algorithm>

namespace gl::game {
namespace {
constexpr std::uint8_t kOpaque = 255;

std::uint32_t frame_at(std::uint64_t elapsed_ms, float delay_ms, std::uint32_t play_frames) {
    if (play_frames == 0 || !(delay_ms > 0.0f)) return 0;
    const double index = static_cast<double>(elapsed_ms) / static_cast<double>(delay_ms);
    if (!(index >= 0.0)) return 1;
    const auto clamped = static_cast<std::uint32_t>(
        std::min<double>(index, static_cast<double>(play_frames - 1)));
    return 1 + clamped;
}
} // namespace

std::vector<MagicDraw> magic_draws(const gl::assets::MdfFile& def, std::int32_t x,
                                   std::int32_t y, std::uint64_t elapsed_ms) {
    std::vector<MagicDraw> draws;
    for (int layer : {2, 3}) {
        for (const gl::assets::MdfRecord& record :
             def.blocks[static_cast<std::size_t>(layer)]) {
            if (record.sprite.empty()) continue;
            if (record.keys.size() < 2) continue;
            if (record.duration_ms != 0 && elapsed_ms >= record.duration_ms) continue;
            const std::uint32_t play_frames = record.keys[1].word(0x24);
            const float delay_ms = record.keys[0].f32(0x04);
            const std::uint32_t frame = frame_at(elapsed_ms, delay_ms, play_frames);
            if (frame == 0) continue;
            MagicDraw draw;
            draw.layer = layer;
            draw.record = &record;
            draw.sprite = record.sprite;
            draw.world_x = x + record.offset_x;
            draw.world_y = y + record.offset_y;
            draw.frame = frame;
            draw.opacity = static_cast<std::uint8_t>(
                std::min<std::uint32_t>(record.keys[0].word(0x14), kOpaque));
            draws.push_back(std::move(draw));
        }
    }
    return draws;
}
} // namespace gl::game
```

- [ ] **Step 4: Run the frame-math test**

```powershell
cmake --build build
build\bin\gl_game_tests.exe --test-case="*magic view*"
```

Expected: PASS (4 cases).

- [ ] **Step 5: Write the failing runtime test**

Create `tests/game/test_magic_runtime.cpp`:

```cpp
#include "gl/game/magic_runtime.hpp"
#include "gl/assets/cp1251.hpp"
#include "gl/assets/vfs.hpp"
#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string_view>
#include <vector>

namespace {
void put_u32(std::vector<std::uint8_t>& out, std::uint32_t value) {
    for (int i = 0; i < 4; ++i)
        out.push_back(static_cast<std::uint8_t>((value >> (8 * i)) & 0xFF));
}
void put_string(std::vector<std::uint8_t>& out, std::string_view text) {
    put_u32(out, static_cast<std::uint32_t>(text.size()));
    out.insert(out.end(), text.begin(), text.end());
}

std::vector<std::uint8_t> one_mdf(std::uint32_t timeline) {
    constexpr std::array<std::size_t, 7> kHeaderOrder{2, 0, 1, 3, 4, 5, 6};
    constexpr std::array<std::size_t, 10> kKeyOrder{2, 3, 5, 9, 6, 1, 4, 7, 8, 0};
    std::vector<std::uint8_t> out;
    out.insert(out.end(), {'M', 'D', 'F', ' '});
    put_u32(out, timeline);
    for (int block = 0; block < 5; ++block) {
        const bool has_record = block == 2;
        put_u32(out, has_record ? 1u : 0u);
        if (!has_record) continue;
        std::array<std::uint32_t, 7> header{};
        header[2] = 14;
        for (std::size_t slot : kHeaderOrder) put_u32(out, header[slot]);
        put_string(out, "");
        put_string(out, "visualization\\light_b.csx");
        put_u32(out, 2);
        for (int key = 0; key < 2; ++key) {
            std::array<std::uint32_t, 10> words{};
            if (key == 0) {
                const float delay = 76.92308f;
                std::memcpy(&words[0x04 / 4], &delay, sizeof(delay));
                words[0x14 / 4] = 128;
            } else {
                words[0x24 / 4] = 13;
            }
            for (std::size_t slot : kKeyOrder) put_u32(out, words[slot]);
        }
    }
    put_u32(out, 1);
    return out;
}

bool game_dir_available() { return std::getenv("GL_GAME_DIR") != nullptr; }
} // namespace

TEST_CASE("magic catalog: loads once and caches") {
    int loads = 0;
    gl::game::MagicCatalog catalog([&](std::string_view name) -> gl::Result<gl::assets::Bytes> {
        ++loads;
        CHECK(name == "vis_light");
        return one_mdf(1000);
    });
    auto first = catalog.load("vis_light");
    REQUIRE(first.has_value());
    auto second = catalog.load("vis_light");
    REQUIRE(second.has_value());
    CHECK(first.value() == second.value());
    CHECK(loads == 1);
    CHECK(first.value()->timeline_ms == 1000);
}

TEST_CASE("magic catalog: propagates loader errors without caching") {
    int loads = 0;
    gl::game::MagicCatalog catalog([&](std::string_view) -> gl::Result<gl::assets::Bytes> {
        ++loads;
        return gl::Error{gl::ErrorCode::io, "missing"};
    });
    auto first = catalog.load("nope");
    REQUIRE_FALSE(first.has_value());
    CHECK(first.error().code == gl::ErrorCode::io);
    REQUIRE_FALSE(catalog.load("nope").has_value());
    CHECK(loads == 2);
}

TEST_CASE("magic runtime: spawns and expires after timeline plus zombie time") {
    gl::game::MagicCatalog catalog([](std::string_view) { return one_mdf(1000); });
    gl::game::MagicRuntime runtime;
    runtime.set_catalog(&catalog);

    REQUIRE(runtime.spawn("vis_light", 10, 20, 500).has_value());
    REQUIRE(runtime.active().size() == 1);
    CHECK(runtime.active()[0].name == "vis_light");
    CHECK(runtime.active()[0].x == 10);
    CHECK(runtime.active()[0].y == 20);
    CHECK(runtime.active()[0].start_ms == 500);

    runtime.update(500 + 1000 + gl::game::kMagicPostTimelineMs);
    CHECK(runtime.active().size() == 1);
    runtime.update(500 + 1000 + gl::game::kMagicPostTimelineMs + 1);
    CHECK(runtime.active().empty());
}

TEST_CASE("magic runtime: unknown definition is rejected") {
    gl::game::MagicCatalog catalog([](std::string_view) -> gl::Result<gl::assets::Bytes> {
        return gl::Error{gl::ErrorCode::format, "bad"};
    });
    gl::game::MagicRuntime runtime;
    runtime.set_catalog(&catalog);
    CHECK_FALSE(runtime.spawn("nope", 0, 0, 0).has_value());
    CHECK(runtime.active().empty());
}

TEST_CASE("magic runtime: clear removes active effects") {
    gl::game::MagicCatalog catalog([](std::string_view) { return one_mdf(1000); });
    gl::game::MagicRuntime runtime;
    runtime.set_catalog(&catalog);
    REQUIRE(runtime.spawn("vis_light", 0, 0, 0).has_value());
    runtime.clear();
    CHECK(runtime.active().empty());
}

TEST_CASE("magic catalog: reads the retail vis definitions" *
          doctest::skip(!game_dir_available())) {
    const char* dir = std::getenv("GL_GAME_DIR");
    REQUIRE(dir != nullptr);
    auto vfs = gl::assets::GameVfs::mount(dir);
    REQUIRE(vfs.has_value());
    const gl::assets::GameVfs* vfs_ptr = &vfs.value();
    auto catalog = gl::game::MagicCatalog([vfs_ptr](std::string_view name) {
        std::string path = "magic/";
        path += name;
        path += ".mdf";
        return vfs_ptr->read(gl::assets::normalize_virtual_path(path));
    });
    struct Expect { const char* name; std::uint32_t timeline; };
    for (const Expect& item : {Expect{"vis_light", 1000}, Expect{"vis_gods", 900},
                               Expect{"vis_elementals", 910}, Expect{"vis_dark", 1150}}) {
        auto def = catalog.load(item.name);
        INFO(item.name);
        REQUIRE(def.has_value());
        CHECK(def.value()->timeline_ms == item.timeline);
    }
}
```

- [ ] **Step 6: Write `magic_runtime`**

Create `src/game/include/gl/game/magic_runtime.hpp`:

```cpp
#pragma once
#include "gl/assets/bytes.hpp"
#include "gl/assets/mdf.hpp"
#include "gl/assets/result.hpp"

#include <cstdint>
#include <functional>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace gl::game {
constexpr std::uint64_t kMagicPostTimelineMs = 3000;

struct ActiveMagic {
    std::string name;
    std::int32_t x = 0;
    std::int32_t y = 0;
    std::uint64_t start_ms = 0;
    const gl::assets::MdfFile* def = nullptr;
};

class MagicCatalog {
  public:
    using Loader = std::function<gl::Result<gl::assets::Bytes>(std::string_view name)>;

    explicit MagicCatalog(Loader loader = {});
    gl::Result<const gl::assets::MdfFile*> load(std::string_view name);
    void clear();

  private:
    Loader loader_;
    std::map<std::string, gl::assets::MdfFile, std::less<>> cache_;
};

class MagicRuntime {
  public:
    void set_catalog(MagicCatalog* catalog);
    gl::Result<void> spawn(std::string_view name, std::int32_t x, std::int32_t y,
                           std::uint64_t now_ms);
    void update(std::uint64_t now_ms);
    std::span<const ActiveMagic> active() const { return active_; }
    void clear();

  private:
    MagicCatalog* catalog_ = nullptr;
    std::vector<ActiveMagic> active_;
};
} // namespace gl::game
```

Create `src/game/src/magic_runtime.cpp`:

```cpp
#include "gl/game/magic_runtime.hpp"

#include <utility>

namespace gl::game {
MagicCatalog::MagicCatalog(Loader loader) : loader_(std::move(loader)) {}

gl::Result<const gl::assets::MdfFile*> MagicCatalog::load(std::string_view name) {
    const std::string key(name);
    const auto found = cache_.find(key);
    if (found != cache_.end()) return &found->second;
    if (!loader_) return gl::Error{gl::ErrorCode::unsupported, "magic catalog has no loader"};
    auto data = loader_(name);
    if (!data) return data.error();
    auto parsed = gl::assets::parse_mdf(data.value());
    if (!parsed) return parsed.error();
    const auto inserted = cache_.emplace(key, std::move(parsed.value()));
    return &inserted.first->second;
}

void MagicCatalog::clear() { cache_.clear(); }

void MagicRuntime::set_catalog(MagicCatalog* catalog) { catalog_ = catalog; }

gl::Result<void> MagicRuntime::spawn(std::string_view name, std::int32_t x, std::int32_t y,
                                     std::uint64_t now_ms) {
    if (catalog_ == nullptr)
        return gl::Error{gl::ErrorCode::unsupported, "magic runtime has no catalog"};
    auto def = catalog_->load(name);
    if (!def) return def.error();
    active_.push_back(ActiveMagic{std::string(name), x, y, now_ms, def.value()});
    return {};
}

void MagicRuntime::update(std::uint64_t now_ms) {
    for (auto it = active_.begin(); it != active_.end();) {
        const std::uint64_t life =
            static_cast<std::uint64_t>(it->def ? it->def->timeline_ms : 0) +
            kMagicPostTimelineMs;
        if (now_ms >= it->start_ms && now_ms - it->start_ms > life)
            it = active_.erase(it);
        else
            ++it;
    }
}

void MagicRuntime::clear() { active_.clear(); }
} // namespace gl::game
```

- [ ] **Step 7: Register sources, build, and run**

Modify `src/game/CMakeLists.txt`: add `src/magic_runtime.cpp` and `src/magic_view.cpp` to `gl_game`.

```powershell
cmake --build build
build\bin\gl_game_tests.exe --test-case="*magic*"
```

Expected: PASS (frame math + runtime + real catalog case).

- [ ] **Step 8: Checkpoint**

```powershell
git status --short
```

Expected: only Task 2 files. Do not commit.

---

### Task 3: `LE_CastMagic` native and services

**Files:**
- Modify: `src/script/include/gl/script/native_registry.hpp`
- Modify: `src/script/src/native_registry.cpp`
- Create: `tests/script/test_magic_native.cpp`
- Modify: `tests/script/CMakeLists.txt`
- Modify: `tests/script/test_inventory_mutations.cpp` (38 → 39)
- Modify: `tests/script/test_trade_native.cpp` (38 → 39)
- Modify: `tests/script/test_transfer_natives.cpp` (38 → 39)
- Modify: `tools/glscript/main.cpp`

**Interfaces:**
- Produces:
  ```cpp
  struct MagicAccess {
      std::function<void(std::string_view name, std::int32_t x, std::int32_t y)> cast;
  };
  struct NativeServices { /* ... */ MagicAccess magic; };
  ```
- `NativeRegistry::find(0x2000002)->support == NativeSupport::supported`, arity 3, return `std::int32_t{0}`.

- [ ] **Step 1: Write the failing native test**

Create `tests/script/test_magic_native.cpp`:

```cpp
#include "gl/assets/cs.hpp"
#include "gl/game/game_script_host.hpp"
#include "gl/script/globals.hpp"
#include "gl/script/native_registry.hpp"
#include "gl/script/script_vm.hpp"

#include <doctest/doctest.h>
#include <array>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
constexpr std::uint32_t kCastMagic = 0x2000002;

gl::assets::CsNode make_node(std::int32_t opcode) {
    gl::assets::CsNode node;
    node.opcode = opcode;
    return node;
}
gl::assets::CsNode make_num(double value) {
    auto node = make_node(24);
    node.value = value;
    return node;
}
gl::assets::CsNode make_str(std::string text) {
    auto node = make_node(22);
    node.text = std::move(text);
    return node;
}
gl::assets::CsNode make_str_var(std::string text) {
    auto node = make_node(23);
    node.text = std::move(text);
    return node;
}
gl::assets::CsNode make_assign(std::int32_t dest, std::int32_t source, std::int32_t next) {
    auto node = make_node(50);
    node.a = dest;
    node.b = source;
    node.d = next;
    return node;
}
gl::assets::CsNode make_func(std::uint32_t id,
                             std::initializer_list<std::int32_t> args) {
    auto node = make_node(48);
    node.value = static_cast<double>(id);
    std::size_t i = 0;
    for (std::int32_t arg : args)
        if (i < node.args.size()) node.args[i++] = arg;
    return node;
}
gl::assets::CsNode make_jmp() {
    auto node = make_node(49);
    node.c = -1;
    node.d = -1;
    return node;
}
} // namespace

TEST_CASE("LE_CastMagic is supported and returns zero") {
    const auto* info = gl::script::NativeRegistry::find(kCastMagic);
    REQUIRE(info != nullptr);
    CHECK(info->support == gl::script::NativeSupport::supported);
    CHECK(info->arity == 3);

    gl::script::NativeServices services;
    std::string name;
    std::int32_t x = -1;
    std::int32_t y = -1;
    services.magic.cast = [&](std::string_view value, std::int32_t px, std::int32_t py) {
        name = std::string(value);
        x = px;
        y = py;
    };
    const gl::script::Value name_arg = std::string("vis_light");
    const gl::script::Value x_arg = std::int32_t{342};
    const gl::script::Value y_arg = std::int32_t{1152};
    const std::array<gl::script::Value, 3> args{name_arg, x_arg, y_arg};
    const gl::script::Value result =
        gl::script::NativeRegistry::call(*info, args, services);
    CHECK(name == "vis_light");
    CHECK(x == 342);
    CHECK(y == 1152);
    CHECK(std::get<std::int32_t>(result) == 0);
}

TEST_CASE("LE_CastMagic rejects malformed arguments") {
    gl::script::NativeServices services;
    bool called = false;
    std::vector<std::string> messages;
    services.log = [&](std::string_view text) { messages.emplace_back(text); };
    services.magic.cast = [&](std::string_view, std::int32_t, std::int32_t) { called = true; };
    const gl::script::Value name_arg = std::string("vis_light");
    const std::array<gl::script::Value, 1> args{name_arg};
    const gl::script::Value result = gl::script::NativeRegistry::call(
        *gl::script::NativeRegistry::find(kCastMagic), args, services);
    CHECK_FALSE(called);
    CHECK(std::get<std::int32_t>(result) == 0);
    REQUIRE(messages.size() == 1);
    CHECK(messages.front().find("LE_CastMagic") != std::string::npos);
}

TEST_CASE("vm: LE_CastMagic dispatch reaches the magic service") {
    std::vector<gl::assets::CsNode> nodes(7);
    nodes[0] = make_assign(1, 2, 4);
    nodes[1] = make_str_var("result");
    nodes[2] = make_func(kCastMagic, {3, 5, 6});
    nodes[3] = make_str("vis_light");
    nodes[4] = make_jmp();
    nodes[5] = make_num(342.0);
    nodes[6] = make_num(1152.0);

    gl::script::NativeServices services;
    std::string name;
    std::int32_t x = -1;
    std::int32_t y = -1;
    services.magic.cast = [&](std::string_view value, std::int32_t px, std::int32_t py) {
        name = std::string(value);
        x = px;
        y = py;
    };
    gl::game::GameScriptHost host(services);
    gl::script::ScriptVm vm(std::move(nodes), host);
    vm.set_globals(std::vector<gl::script::ScriptGlobal>{
        gl::script::ScriptGlobal{"int", "result", std::int32_t{0}}});
    vm.restart(true);
    while (vm.step()) {
    }
    CHECK_FALSE(vm.failed());
    CHECK(name == "vis_light");
    CHECK(x == 342);
    CHECK(y == 1152);
}
```

- [ ] **Step 2: Register and run to verify it fails**

Modify `tests/script/CMakeLists.txt`: add `test_magic_native.cpp` to `gl_script_tests` (it links only `gl_script`, but the test uses `gl::game::GameScriptHost`; change that target to link `gl_script gl_game`, matching `gl_script_real_tests`).

```powershell
cmake --build build
build\bin\gl_script_tests.exe --test-case="*CastMagic*"
```

Expected: compile errors because `NativeServices::magic` and the supported native do not exist.

- [ ] **Step 3: Add `MagicAccess` and the native**

Modify `src/script/include/gl/script/native_registry.hpp`:

```cpp
struct MagicAccess {
    std::function<void(std::string_view name, std::int32_t x, std::int32_t y)> cast;
};

struct NativeServices {
    // ... existing fields ...
    MagicAccess magic;
};
```

Modify `src/script/src/native_registry.cpp`: add the handler next to `native_play_sound`:

```cpp
Value native_cast_magic(std::span<const Value> args, NativeServices& services) {
    if (args.size() < 3 || !is_string(args[0]) || !is_numeric(args[1]) ||
        !is_numeric(args[2])) {
        warn_native("script native LE_CastMagic: invalid arguments", services);
        return std::int32_t{0};
    }
    if (services.magic.cast)
        services.magic.cast(as_string(args[0]), as_int(args[1]), as_int(args[2]));
    return std::int32_t{0};
}
```

Replace the `0x2000000..0x2000002` loop with:

```cpp
add(0x2000000, NativeSupport::unsupported, "requires world/effect runtime");
add(0x2000001, NativeSupport::unsupported, "requires world/effect runtime");
add(0x2000002, NativeSupport::supported, {}, &native_cast_magic, 3);
```

- [ ] **Step 4: Update the three 38-supported assertions**

In `tests/script/test_inventory_mutations.cpp`, `tests/script/test_trade_native.cpp`, and
`tests/script/test_transfer_natives.cpp`:
- rename the test case text `"native registry reports 38 supported natives"` to
  `"native registry reports 39 supported natives"`;
- change `CHECK(supported == 38);` to `CHECK(supported == 39);`.

- [ ] **Step 5: Wire `glscript`**

In `tools/glscript/main.cpp`, after the existing `services.console` lambda:

```cpp
services.magic.cast = [](std::string_view name, std::int32_t x, std::int32_t y) {
    gl::log(gl::LogLevel::info, "script magic: " + std::string(name) + " " +
                                    std::to_string(x) + " " + std::to_string(y));
};
```

- [ ] **Step 6: Build and run the script tests**

```powershell
cmake --build build
build\bin\gl_script_tests.exe --test-case="*CastMagic*,*39 supported*"
```

Expected: PASS (native unit + VM E2E + updated counts).

- [ ] **Step 7: Checkpoint**

```powershell
git status --short
```

Expected: only Task 3 files. Do not commit.

---

### Task 4: `LevelScreen` cast and render

**Files:**
- Modify: `src/app/include/gl/app/level_screen.hpp`
- Modify: `src/app/src/level_screen.cpp`

**Interfaces:**
- Consumes: `game::MagicCatalog`, `game::MagicRuntime`, `game::magic_draws`, `assets::decode_csx`, `assets::decode_image`, `assets::normalize_virtual_path`, `render::Texture`.
- Produces: `gl::Result<void> LevelScreen::cast_magic(std::string_view, std::int32_t, std::int32_t, std::uint64_t)`.

- [ ] **Step 1: Extend the header**

In `src/app/include/gl/app/level_screen.hpp` add includes:

```cpp
#include <gl/game/magic_runtime.hpp>
#include <gl/game/magic_view.hpp>
```

Add the public method after `bool set_door_state(...)`:

```cpp
gl::Result<void> cast_magic(std::string_view name, std::int32_t x, std::int32_t y,
                            std::uint64_t now_ms);
```

Add private methods before `draw_debug_overlay`:

```cpp
gl::Result<gl::render::Texture> load_magic_texture(std::string_view sprite) const;
void draw_magic(SDL_Renderer* renderer, std::uint64_t now_ms, int layer);
```

Add members after `doors_`:

```cpp
gl::game::MagicCatalog magic_catalog_;
gl::game::MagicRuntime magic_;
std::map<std::string, gl::render::Texture, std::less<>> magic_textures_;
```

- [ ] **Step 2: Build to verify the missing definitions**

```powershell
cmake --build build
```

Expected: link/compile errors for `cast_magic`, `load_magic_texture`, `draw_magic`.

- [ ] **Step 3: Initialize the catalog and move-rebind it**

In `LevelScreen::load`, after `screen.vfs_ = &vfs;`:

```cpp
const gl::assets::GameVfs* vfs_ptr = &vfs;
screen.magic_catalog_ = gl::game::MagicCatalog([vfs_ptr](std::string_view name) {
    std::string path = "magic/";
    path += name;
    path += ".mdf";
    return vfs_ptr->read(gl::assets::normalize_virtual_path(path));
});
screen.magic_.set_catalog(&screen.magic_catalog_);
```

`vfs_`/`vfs_ptr` points into the `GameVfs` owned by the caller; it outlives
`LevelScreen` by the `LevelScreen::load` contract.

In the move constructor initializer list, insert the new members immediately after
`doors_(std::move(other.doors_)),` and before `simulated_ms_(other.simulated_ms_),`
(matching the header declaration order):

```cpp
doors_(std::move(other.doors_)),
magic_catalog_(std::move(other.magic_catalog_)),
magic_(std::move(other.magic_)),
magic_textures_(std::move(other.magic_textures_)),
simulated_ms_(other.simulated_ms_),
```

and in the move-constructor body, after `if (other.hero_) { ... }`:

```cpp
magic_.set_catalog(&magic_catalog_);
```

- [ ] **Step 4: Implement `cast_magic` and texture loading**

Add after `set_door_state` in `src/app/src/level_screen.cpp`:

```cpp
Result<void> LevelScreen::cast_magic(std::string_view name, std::int32_t x,
                                     std::int32_t y, std::uint64_t now_ms) {
    if (vfs_ == nullptr || renderer_ == nullptr)
        return Error{ErrorCode::io, "level screen is not ready"};
    return magic_.spawn(name, x, y, now_ms);
}

Result<gl::render::Texture> LevelScreen::load_magic_texture(std::string_view sprite) const {
    if (vfs_ == nullptr || renderer_ == nullptr)
        return Error{ErrorCode::io, "level screen is not ready"};
    const std::string path =
        "magic/bitmap/" + gl::assets::normalize_virtual_path(sprite);
    auto data = vfs_->read(path);
    if (!data) return data.error();
    if (path.size() > 4 && path.substr(path.size() - 4) == ".csx") {
        auto csx = gl::assets::decode_csx(data.value());
        if (!csx) return csx.error();
        const gl::assets::Image image{csx.value().width, csx.value().height,
                                      std::move(csx.value().rgba)};
        return gl::render::Texture::from_image(renderer_, image);
    }
    auto image = gl::assets::decode_image(data.value());
    if (!image) return image.error();
    return gl::render::Texture::from_image(renderer_, image.value());
}
```

Add includes at the top of `level_screen.cpp`:

```cpp
#include <gl/assets/cp1251.hpp>
#include <gl/game/magic_view.hpp>
```

- [ ] **Step 5: Render the two layers**

Add before `void LevelScreen::draw_debug_overlay`:

```cpp
void LevelScreen::draw_magic(SDL_Renderer* renderer, std::uint64_t now_ms, int layer) {
    for (const gl::game::ActiveMagic& active : magic_.active()) {
        if (active.def == nullptr) continue;
        const std::uint64_t elapsed =
            now_ms >= active.start_ms ? now_ms - active.start_ms : 0;
        for (const gl::game::MagicDraw& draw :
             gl::game::magic_draws(*active.def, active.x, active.y, elapsed)) {
            if (draw.layer != layer) continue;
            auto found = magic_textures_.find(draw.sprite);
            if (found == magic_textures_.end()) {
                auto loaded = load_magic_texture(draw.sprite);
                if (!loaded) {
                    gl::log(gl::LogLevel::warning,
                            "magic '" + draw.sprite + "': " + loaded.error().message);
                    continue;
                }
                found = magic_textures_.emplace(draw.sprite, std::move(loaded.value())).first;
            }
            const gl::render::Texture& texture = found->second;
            const std::uint32_t sheet_frames = draw.record->frame_count;
            if (sheet_frames < 2) continue;
            const int frame_height = texture.height() / static_cast<int>(sheet_frames);
            if (frame_height <= 0) continue;
            if (texture.height() % static_cast<int>(sheet_frames) != 0) continue;
            const int frame_index = std::clamp(static_cast<int>(draw.frame), 1,
                                               static_cast<int>(sheet_frames) - 1);
            const SDL_Rect source{0, frame_height * frame_index, texture.width(),
                                  frame_height};
            const float width = static_cast<float>(texture.width());
            const float height = static_cast<float>(frame_height);
            const SDL_FRect destination = gl::render::to_screen(
                camera_, static_cast<float>(draw.world_x) - width * 0.5f,
                static_cast<float>(draw.world_y) - height, width, height);
            if (!rect_visible(destination, screen_w_, screen_h_)) continue;
            SDL_SetTextureBlendMode(texture.get(), SDL_BLENDMODE_BLEND);
            SDL_SetTextureAlphaMod(texture.get(), draw.opacity);
            SDL_RenderCopyF(renderer, texture.get(), &source, &destination);
            SDL_SetTextureAlphaMod(texture.get(), 255);
        }
    }
}
```

- [ ] **Step 6: Insert the draw calls into `render`**

In `LevelScreen::render`, after the `animations_` loop and before the persons block:

```cpp
magic_.update(elapsed_ms);
draw_magic(renderer, elapsed_ms, 2);
```

After the closing brace of the persons/hero block (after `draw_pass(PersonPass::body);` and its block), before `if (options.walkable_overlay)`:

```cpp
draw_magic(renderer, elapsed_ms, 3);
```

- [ ] **Step 7: Build**

```powershell
cmake --build build
```

Expected: `gl_app` and `glgame` link successfully.

- [ ] **Step 8: Checkpoint**

```powershell
git status --short
```

Expected: only Task 4 files. Do not commit.

---

### Task 5: glgame integration, screenshots, and real script call sites

**Files:**
- Modify: `tools/glgame/main.cpp`
- Modify: `tests/app/test_glgame_screenshot.cpp`
- Create: `tests/script/test_real_cast_magic.cpp`
- Modify: `tests/script/CMakeLists.txt` (add the real test to `gl_script_real_tests`)

**Interfaces:**
- Consumes: `LevelScreen::cast_magic`, `NativeServices::magic.cast`.
- Produces: `glgame --cast-magic <name> <x> <y>`; screenshot gate.

- [ ] **Step 1: Write the failing screenshot test**

Append to `tests/app/test_glgame_screenshot.cpp` (near the other screenshot cases):

```cpp
TEST_CASE("glgame --cast-magic renders the visual magic effect") {
    const char* game_dir = std::getenv("GL_GAME_DIR");
    REQUIRE(game_dir != nullptr);

    TempDir temp;
    const fs::path config = write_test_config(temp.path, true);
    const fs::path baseline_png = temp.path / "baseline.png";
    const fs::path cast_png = temp.path / "cast.png";

    const std::vector<std::string> common = {"--level",       "l1_1",
                                             "--no-persons",  "--camera-x",
                                             "0",             "--camera-y",
                                             "0",             "--sim-ms",
                                             "300"};
    std::vector<std::string> baseline_args = common;
    const int baseline_code =
        run_glgame(screenshot_arguments(game_dir, config, baseline_png, baseline_args));
    REQUIRE(fs::exists(baseline_png));
    CHECK(baseline_code == 0);

    std::vector<std::string> cast_args = common;
    cast_args.insert(cast_args.end(),
                     {"--cast-magic", "vis_light", "160", "240"});
    const int cast_code =
        run_glgame(screenshot_arguments(game_dir, config, cast_png, cast_args));
    REQUIRE(fs::exists(cast_png));
    CHECK(cast_code == 0);

    int base_w = 0, base_h = 0, cast_w = 0, cast_h = 0;
    const auto base = read_png(baseline_png, base_w, base_h);
    const auto cast = read_png(cast_png, cast_w, cast_h);
    REQUIRE(base.size() == cast.size());
    std::size_t changed = 0;
    for (std::size_t i = 0; i + 3 < base.size(); i += 4) {
        if (base[i] != cast[i] || base[i + 1] != cast[i + 1] ||
            base[i + 2] != cast[i + 2])
            ++changed;
    }
    CAPTURE(changed);
    CHECK(changed > 500);
}
```

- [ ] **Step 2: Register the real script test and run to fail**

Create `tests/script/test_real_cast_magic.cpp`:

```cpp
#include "gl/assets/cp1251.hpp"
#include "gl/assets/cs.hpp"
#include "gl/assets/vfs.hpp"

#include <cstdlib>
#include <doctest/doctest.h>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {
bool game_dir_available() { return std::getenv("GL_GAME_DIR") != nullptr; }

struct CastCall {
    std::string name;
    std::int32_t x = 0;
    std::int32_t y = 0;
};

std::vector<CastCall> casts_in(std::span<const gl::assets::CsNode> nodes) {
    std::vector<CastCall> calls;
    for (const gl::assets::CsNode& node : nodes) {
        if (node.opcode != 48 || node.value != 33554434.0) continue;
        const auto arg = [&](std::size_t index) -> const gl::assets::CsNode& {
            return nodes[static_cast<std::size_t>(node.args[index])];
        };
        const gl::assets::CsNode& name = arg(0);
        const gl::assets::CsNode& x = arg(1);
        const gl::assets::CsNode& y = arg(2);
        REQUIRE(name.opcode == 22);
        REQUIRE(x.opcode == 24);
        REQUIRE(y.opcode == 24);
        calls.push_back(CastCall{name.text, static_cast<std::int32_t>(x.value),
                                 static_cast<std::int32_t>(y.value)});
    }
    return calls;
}

std::vector<CastCall> casts_in_file(gl::assets::GameVfs& vfs, std::string_view path) {
    auto data = vfs.read(path);
    REQUIRE(data.has_value());
    auto nodes = gl::assets::parse_cs(data.value());
    REQUIRE(nodes.has_value());
    return casts_in(nodes.value());
}
} // namespace

TEST_CASE("real cast magic: shipped dialogs contain the seven visual casts" *
          doctest::skip(!game_dir_available())) {
    const char* dir = std::getenv("GL_GAME_DIR");
    REQUIRE(dir != nullptr);
    auto vfs = gl::assets::GameVfs::mount(dir);
    REQUIRE(vfs.has_value());

    const auto nature = casts_in_file(
        vfs.value(), "scripts/dialogs/l12_2.p234_nature_wizard.d234.age.cs");
    REQUIRE(nature.size() == 1);
    CHECK(nature[0].name == "vis_light");
    CHECK(nature[0].x == 342);
    CHECK(nature[0].y == 1152);

    const auto ghost = casts_in_file(
        vfs.value(), "scripts/dialogs/l2_1/l0.p358_good_ghost.d358.age.cs");
    REQUIRE(ghost.size() == 1);
    CHECK(ghost[0].name == "vis_gods");
    CHECK(ghost[0].x == 804);
    CHECK(ghost[0].y == 531);

    const auto soul = casts_in_file(
        vfs.value(), "scripts/dialogs/scen2/l37_1_soul_1.age.cs");
    REQUIRE(soul.size() == 1);
    CHECK(soul[0].name == "vis_elementals");
    CHECK(soul[0].x == 1032);
    CHECK(soul[0].y == 729);

    const auto belobog = casts_in_file(
        vfs.value(), "scripts/dialogs/scen2/l93_4.p286_belobog.d286.age.cs");
    REQUIRE(belobog.size() == 1);
    CHECK(belobog[0].name == "vis_light");
    CHECK(belobog[0].x == 888);
    CHECK(belobog[0].y == 1035);

    const auto volkodlak = casts_in_file(
        vfs.value(),
        "scripts/dialogs/zlato_czen_1/l62.p114_volkodlak_human.d114.age.cs");
    REQUIRE(volkodlak.size() == 3);
    for (const CastCall& call : volkodlak) {
        CHECK(call.name == "vis_dark");
        CHECK(call.x == 624);
        CHECK(call.y == 369);
    }
}
```

Modify `tests/script/CMakeLists.txt`: add `test_real_cast_magic.cpp` to `gl_script_real_tests`.

```powershell
cmake --build build
build\bin\glgame_screenshot_tests.exe --test-case="*cast-magic*"
build\bin\gl_script_real_tests.exe --test-case="*cast magic*"
```

Expected: both fail (`glgame` does not know `--cast-magic`; the real test file compiles but the screenshot case fails first).

- [ ] **Step 3: Add the glgame option and parsing**

In `tools/glgame/main.cpp` `struct Options`, add:

```cpp
std::string cast_magic;
bool has_cast_magic = false;
int cast_x = 0;
int cast_y = 0;
```

In `print_usage`, add after the `--screenshot` line:

```cpp
"  --cast-magic <name> <x> <y> Spawn a visual magic effect at world (x, y)\n"
```

In `parse_args`, add a branch before `--screenshot`:

```cpp
} else if (arg == "--cast-magic") {
    if (!next_value(arg, value)) return ParseStatus::error;
    options.cast_magic = std::string(value);
    if (!next_value(arg, value) || !parse_int(value, options.cast_x)) {
        std::fputs("glgame: invalid --cast-magic x\n", stderr);
        return ParseStatus::error;
    }
    if (!next_value(arg, value) || !parse_int(value, options.cast_y)) {
        std::fputs("glgame: invalid --cast-magic y\n", stderr);
        return ParseStatus::error;
    }
    options.has_cast_magic = true;
```

- [ ] **Step 4: Spawn after boot and wire the dialog service**

In `Game::boot()`, after the `if (options_.diary) open_diary();` line and before the
`gl::log(... "boot complete" ...)` call:

```cpp
if (options_.has_cast_magic) {
    if (!level_) {
        gl::log(gl::LogLevel::warning,
                "glgame: --cast-magic requires a loaded level");
    } else {
        const auto cast = level_->cast_magic(
            options_.cast_magic, options_.cast_x, options_.cast_y,
            level_->simulation().time_ms());
        if (!cast) {
            gl::log(gl::LogLevel::warning,
                    "glgame: --cast-magic failed: " + cast.error().message);
        } else {
            gl::log(gl::LogLevel::info,
                    "glgame: cast " + options_.cast_magic + " at (" +
                        std::to_string(options_.cast_x) + ", " +
                        std::to_string(options_.cast_y) + ")");
        }
    }
}
```

In `open_dialog`, next to `context->host.services().trade_panel = ...`:

```cpp
context->host.services().magic.cast =
    [this](std::string_view name, std::int32_t x, std::int32_t y) {
        if (!level_) {
            gl::log(gl::LogLevel::warning,
                    "script magic '" + std::string(name) + "': no level");
            return;
        }
        const auto result = level_->cast_magic(name, x, y,
                                               level_->simulation().time_ms());
        if (!result) {
            gl::log(gl::LogLevel::warning,
                    "script magic '" + std::string(name) + "': " +
                        result.error().message);
        }
    };
```

- [ ] **Step 5: Build and run the integrated tests**

```powershell
cmake --build build
build\bin\glgame_screenshot_tests.exe --test-case="*cast-magic*"
build\bin\gl_script_real_tests.exe --test-case="*cast magic*"
```

Expected: PASS. If the screenshot diff is below the threshold, inspect the PNG: the
effect must be visible; do not lower the threshold without a screenshot check.

- [ ] **Step 6: Checkpoint**

```powershell
git status --short
```

Expected: only Task 5 files. Do not commit.

---

### Task 6: Verification, docs, and completion

**Files:**
- Modify: `docs/STATUS.md`
- Modify: `docs/PROJECT.md`
- Modify: `docs/DECISIONS.md` (only if the manual assumptions in D-118 change)

- [ ] **Step 1: Run focused verification**

```powershell
cmake --build build
build\bin\gl_assets_tests.exe --test-case="*mdf*"
build\bin\gl_assets_real_tests.exe --test-case="*mdf*"
build\bin\gl_game_tests.exe --test-case="*magic*"
build\bin\gl_script_tests.exe --test-case="*CastMagic*,*39 supported*"
build\bin\gl_script_real_tests.exe --test-case="*cast magic*"
build\bin\glgame_screenshot_tests.exe --test-case="*cast-magic*"
```

Expected: all focused cases PASS; the real tests report 97 MDFs and the 4 `vis_*`
values.

- [ ] **Step 2: Run the full suite**

```powershell
$env:GL_GAME_DIR="I:\Games\Златогорье-2"
ctest --test-dir build --output-on-failure
```

Expected: all test executables pass (the current suite is 21/21; capture the actual
count and time). If any test fails, fix it and rerun the full suite; do not weaken a
test.

- [ ] **Step 3: Update `docs/STATUS.md`**

Replace the P5g status line with a done section recording:
- implemented files (`mdf`, `magic_runtime`, `magic_view`, `level_screen`, `native_registry`, `glgame`);
- real MDF 97/97 and the 4 `vis_*` oracle values;
- focused test counts and the full `ctest` result with `GL_GAME_DIR`;
- screenshot file names/hashes if produced (not committed);
- `Manual gate open (пользователь)`: the 4 `--cast-magic` screenshots and the 5 dialog
  scenes compared with the original.
- next step: keep the P5g manual gate open; next subproject per `PROJECT.md`.

- [ ] **Step 4: Update `docs/PROJECT.md`**

Change the P5g paragraph status from “design approved / implementation not started” to
“implemented (automated green), manual gate open”, with the exact `ctest` result and
the relevant file names.

- [ ] **Step 5: Re-run the spec self-review**

Check against `docs/specs/2026-11-27-p5g-visual-cast-magic-design.md`:
- every §2 “Входит” item has an implementing task above;
- every §8 acceptance command was actually run and recorded;
- no `TBD`/`TODO` in the new docs;
- if a manual assumption from D-118 changed, update D-118 and the spec instead of
  leaving the code and docs inconsistent.

- [ ] **Step 6: Final checkpoint**

```powershell
git status --short
```

Expected: only the planned source/test/docs files. Do not commit unless the user asks.
