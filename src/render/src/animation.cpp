#include "gl/render/animation.hpp"

namespace gl::render {

std::size_t animation_frame_index(std::uint64_t elapsed_ms, std::uint32_t delay_ms,
                                  std::size_t frame_count) {
    if (frame_count == 0) return 0;
    const std::uint64_t delay = delay_ms == 0 ? 1 : delay_ms;
    return static_cast<std::size_t>((elapsed_ms / delay) % frame_count);
}

}
