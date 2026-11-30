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
