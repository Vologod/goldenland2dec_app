#pragma once
#include "gl/assets/result.hpp"
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace gl::assets {
struct AudioClip {
    std::uint32_t sample_rate = 0;
    std::uint16_t channels = 0;
    std::vector<std::int16_t> samples;
    std::size_t frame_count() const {
        return channels == 0 ? 0 : samples.size() / channels;
    }
};

Result<AudioClip> decode_wav(std::span<const std::uint8_t> data);
Result<AudioClip> decode_ogg(std::span<const std::uint8_t> data);
} // namespace gl::assets
