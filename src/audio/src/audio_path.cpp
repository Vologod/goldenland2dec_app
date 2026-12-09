#include "gl/audio/audio_path.hpp"
#include "gl/assets/cp1251.hpp"
#include "gl/assets/log.hpp"

namespace gl::audio {

std::optional<ResolvedAudio> resolve_audio_path(const FileLoader& loader, std::string_view name) {
    std::string base = gl::assets::normalize_virtual_path(name);
    std::string explicit_ext;
    if (base.size() > 4 && base[base.size() - 4] == '.') {
        explicit_ext = base.substr(base.size() - 4);
        if (explicit_ext == ".wav" || explicit_ext == ".ogg") {
            if (loader && loader(base)) return ResolvedAudio{base, explicit_ext == ".ogg"};
        }
        base.resize(base.size() - 4);
    }
    for (const char* ext : {".wav", ".ogg"}) {
        if (explicit_ext == ext) continue;
        const std::string candidate = base + ext;
        if (loader && loader(candidate)) return ResolvedAudio{candidate, ext[1] == 'o'};
    }
    gl::log(gl::LogLevel::warning, "audio: cannot resolve sound path: " + std::string(name));
    return std::nullopt;
}
}
