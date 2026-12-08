#include "gl/audio/sound_bank.hpp"
#include "gl/assets/cp1251.hpp"
#include "gl/assets/log.hpp"
#include <string>
#include <utility>
#include <vector>

namespace gl::audio {
namespace {
bool has_audio_ext(std::string_view path) {
    if (path.size() >= 4) {
        const std::string_view ext = path.substr(path.size() - 4);
        if (ext == ".wav" || ext == ".ogg") return true;
    }
    return false;
}
std::vector<std::string> candidates(const std::string& normalized) {
    std::string base;
    if (normalized.rfind("sounds/", 0) == 0 || normalized.rfind("music/", 0) == 0)
        base = normalized;
    else
        base = "sounds/dialogs/" + normalized;
    if (has_audio_ext(base)) return {base};
    return {base + ".wav", base + ".ogg"};
}
} // namespace

SoundBank::SoundBank(Loader loader, Decoder decoder)
    : loader_(std::move(loader)), decoder_(std::move(decoder)) {}

void SoundBank::clear() { cache_.clear(); }

std::shared_ptr<const gl::assets::AudioClip> SoundBank::get(std::string_view name) {
    const std::string key = gl::assets::normalize_virtual_path(name);
    if (const auto it = cache_.find(key); it != cache_.end()) return it->second;
    if (!loader_) {
        cache_.emplace(key, nullptr);
        return nullptr;
    }
    for (const std::string& candidate : candidates(key)) {
        auto bytes = loader_(candidate);
        if (!bytes) continue;
        gl::Result<gl::assets::AudioClip> clip =
            decoder_ ? decoder_(candidate, bytes.value())
                     : (candidate.substr(candidate.size() - 4) == ".ogg"
                            ? gl::assets::decode_ogg(bytes.value())
                            : gl::assets::decode_wav(bytes.value()));
        if (!clip) {
            gl::log(gl::LogLevel::warning,
                    "audio: cannot decode '" + candidate + "': " + clip.error().message);
            cache_.emplace(key, nullptr);
            return nullptr;
        }
        auto stored = std::make_shared<const gl::assets::AudioClip>(std::move(clip.value()));
        cache_.emplace(key, stored);
        return stored;
    }
    gl::log(gl::LogLevel::warning, "audio: sound not found: " + key);
    cache_.emplace(key, nullptr);
    return nullptr;
}
} // namespace gl::audio
