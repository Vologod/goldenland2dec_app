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
