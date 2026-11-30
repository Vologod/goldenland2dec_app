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
