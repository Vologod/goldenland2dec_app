#pragma once
#include "gl/assets/bytes.hpp"
#include "gl/assets/cp1251.hpp"
#include "gl/assets/result.hpp"
#include <functional>
#include <optional>
#include <string>
#include <string_view>

namespace gl::audio {

using FileLoader = std::function<gl::Result<gl::assets::Bytes>(std::string_view)>;

struct ResolvedAudio {
    std::string path;
    bool ogg = false;
};

std::optional<ResolvedAudio> resolve_audio_path(const FileLoader& loader, std::string_view name);

}
