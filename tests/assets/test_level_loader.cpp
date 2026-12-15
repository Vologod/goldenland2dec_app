#include "gl/assets/csx.hpp"
#include "gl/assets/lao.hpp"
#include "gl/assets/lvl.hpp"
#include "gl/assets/vfs.hpp"
#include "gl/game/level.hpp"
#include <array>
#include <cstdint>
#include <cstdlib>
#include <doctest/doctest.h>
#include <map>
#include <string>
#include <utility>
#include <vector>

using namespace gl::assets;

namespace {
bool game_dir_available() { return std::getenv("GL_GAME_DIR") != nullptr; }

std::vector<LaoInfo> level_lao(GameVfs &vfs, const std::string &pack) {
    auto data = vfs.read("levels/pack/" + pack + "/data/animated/" + pack + ".lao");
    REQUIRE(data.has_value());
    auto lao = parse_lao(data.value());
    REQUIRE(lao.has_value());
    return std::move(lao.value());
}

std::uint32_t animation_width(GameVfs &vfs, const std::string &pack,
                              std::uint32_t number) {
    auto data = vfs.read("levels/pack/" + pack + "/bitmaps/animated/anim_" +
                         std::to_string(number) + ".csx");
    REQUIRE(data.has_value());
    auto csx = decode_csx(data.value());
    REQUIRE(csx.has_value());
    return csx->width;
}
} // namespace

TEST_CASE("level loader: l1_1 loads background, statics and animations" *
          doctest::skip(!game_dir_available())) {
    const char *dir = std::getenv("GL_GAME_DIR");
    REQUIRE(dir != nullptr);
    auto vfs = GameVfs::mount(dir);
    REQUIRE(vfs.has_value());

    auto level = gl::game::load_level(vfs.value(), "l1_1");
    REQUIRE(level.has_value());

    CHECK(level->name == "l1_1");
    CHECK(level->pack == "l1_1");
    CHECK(level->width == 2760);
    CHECK(level->height == 2016);
    CHECK(level->background.width == 2760);
    CHECK(level->background.height == 2016);
    REQUIRE(level->entrances.size() == 5);
    CHECK(level->entrances[0].name == "L1_1_e_L1_1_4");
    CHECK(level->entrances[0].x == 180);
    CHECK(level->entrances[0].y == 21);
    REQUIRE(level->statics.size() == 2);
    CHECK(level->statics[0].x == 905);
    CHECK(level->statics[0].y == 368);
    CHECK(level->statics[1].x == 2163);
    CHECK(level->statics[1].y == 61);
    REQUIRE(level->animations.size() == 2);
    CHECK(level->animations[0].x == 287);
    CHECK(level->animations[0].y == 150);
    CHECK(level->animations[1].x == 51);
    CHECK(level->animations[1].y == 126);

    auto lao_data = vfs->read("levels/pack/l1_1/data/animated/l1_1.lao");
    REQUIRE(lao_data.has_value());
    auto lao = parse_lao(lao_data.value());
    REQUIRE(lao.has_value());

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
}

TEST_CASE("level loader: statics keep file order and flags" *
          doctest::skip(!game_dir_available())) {
    const char *dir = std::getenv("GL_GAME_DIR");
    REQUIRE(dir != nullptr);
    auto vfs = GameVfs::mount(dir);
    REQUIRE(vfs.has_value());

    auto level = gl::game::load_level(vfs.value(), "l6_2_2");
    REQUIRE(level.has_value());

    const std::array<std::pair<int, int>, 7> expected = {{{762, 1000},
                                                          {1112, 1215},
                                                          {1853, 480},
                                                          {2203, 677},
                                                          {1878, 800},
                                                          {1098, 964},
                                                          {1517, 596}}};
    const std::array<std::string, 7> names = {
        "L6_2_2_static_0", "L6_2_2_static_1", "L6_2_2_static_4",
        "L6_2_2_static_5", "L6_2_2_static_3", "L6_2_2_static_6",
        "L6_2_2_static_2"};
    REQUIRE(level->statics.size() == expected.size());
    for (std::size_t i = 0; i < expected.size(); ++i) {
        CHECK(level->statics[i].x == expected[i].first);
        CHECK(level->statics[i].y == expected[i].second);
        CHECK(level->statics[i].name == names[i]);
        CHECK((level->statics[i].flags & 0xFFFF0000u) == 0x00020000u);
    }
}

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
    CHECK(flagged == 7);
    for (const auto &door : level->doors) {
        REQUIRE(door.alt_cells.size() >= door.cells.size());
        if (door.visual_open()) continue;
        for (const auto &cell : door.alt_cells)
            CHECK(level->mask_cells.alt_at(cell.first / 2, cell.second / 2));
    }
}

TEST_CASE("level loader: door visual state follows SEF is_opened (l6_2_2)" *
          doctest::skip(!game_dir_available())) {
    const char *dir = std::getenv("GL_GAME_DIR");
    REQUIRE(dir != nullptr);
    auto vfs = GameVfs::mount(dir);
    REQUIRE(vfs.has_value());
    auto level = gl::game::load_level(vfs.value(), "l6_2_2");
    REQUIRE(level.has_value());

    auto find_static = [&](std::string_view name) -> const gl::game::LevelStatic * {
        for (const auto &s : level->statics)
            if (s.name == name) return &s;
        return nullptr;
    };
    for (const auto &door : level->doors) {
        const auto *s = find_static(door.static_name);
        REQUIRE(s != nullptr);
        CHECK(((s->flags & 2u) != 0) == !door.visual_open());
    }
    const auto *open = find_static("L6_2_2_static_1");
    REQUIRE(open != nullptr);
    CHECK((open->flags & 2u) == 0);
    const auto *closed = find_static("L6_2_2_static_4");
    REQUIRE(closed != nullptr);
    CHECK((closed->flags & 2u) != 0);

    const auto alt = std::find_if(level->doors.begin(), level->doors.end(),
                                  [](const auto &d) { return d.name == "door_to_holl"; });
    REQUIRE(alt != level->doors.end());
    CHECK(alt->alt_cells.size() == 133);
}

TEST_CASE("level loader: duplicate mask numbers keep distinct source indices" *
          doctest::skip(!game_dir_available())) {
    const char *dir = std::getenv("GL_GAME_DIR");
    REQUIRE(dir != nullptr);
    auto vfs = GameVfs::mount(dir);
    REQUIRE(vfs.has_value());
    auto level = gl::game::load_level(vfs.value(), "l6_2_2");
    REQUIRE(level.has_value());
    std::map<std::uint32_t, const gl::game::LevelMask *> by_index;
    for (const auto &m : level->masks) by_index[m.index] = &m;
    std::map<std::uint32_t, std::vector<std::uint32_t>> by_number;
    for (const auto &m : level->masks) by_number[m.number].push_back(m.index);
    REQUIRE(by_number.count(72) == 1);
    REQUIRE(by_number[72].size() == 2);
    CHECK(by_number[72][0] != by_number[72][1]);
    for (const auto& cell : level->mask_cells.cells) {
        for (std::size_t sub = 0; sub < 4; ++sub) {
            const std::uint16_t id = cell[sub].mask;
            if (id == 0xFFFF) continue;
            const auto it = by_index.find(id);
            REQUIRE(it != by_index.end());
            CHECK(it->second->index == id);
        }
    }
}

TEST_CASE("level loader: missing level reports an error" * doctest::skip(!game_dir_available())) {
    const char *dir = std::getenv("GL_GAME_DIR");
    REQUIRE(dir != nullptr);
    auto vfs = GameVfs::mount(dir);
    REQUIRE(vfs.has_value());

    auto level = gl::game::load_level(vfs.value(), "no_such_level");
    REQUIRE_FALSE(level.has_value());
    CHECK(level.error().code == gl::ErrorCode::format);
}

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
    const std::uint32_t width = animation_width(vfs.value(), "l4_2", 0);
    CHECK(level->animations[0].frames.front().width == width);
    CHECK(level->animations[1].frames.front().width == width);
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
