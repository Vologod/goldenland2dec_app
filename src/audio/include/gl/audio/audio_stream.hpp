#pragma once
#include "gl/assets/bytes.hpp"
#include "gl/audio/stream_source.hpp"
#include <memory>

namespace gl::audio {

enum class StreamFormat { wav, ogg };

std::shared_ptr<StreamSource> open_stream(
    std::shared_ptr<const gl::assets::Bytes> bytes, StreamFormat format,
    bool loop, int out_rate);

}
