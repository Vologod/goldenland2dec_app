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
