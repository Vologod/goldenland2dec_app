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
