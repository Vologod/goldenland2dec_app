#pragma once
#include "gl/assets/audio_clip.hpp"
#include "gl/assets/bytes.hpp"
#include "gl/assets/result.hpp"
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>

namespace gl::audio {
class SoundBank {
  public:
    using Loader = std::function<gl::Result<gl::assets::Bytes>(std::string_view name)>;

    explicit SoundBank(Loader loader = {});

    std::shared_ptr<const gl::assets::AudioClip> get(std::string_view name);
    void clear();

  private:
    Loader loader_;
    std::map<std::string, std::shared_ptr<const gl::assets::AudioClip>, std::less<>> cache_;
};
} // namespace gl::audio
