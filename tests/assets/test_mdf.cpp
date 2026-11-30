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
