#pragma once
#include "gl/assets/lvl.hpp"
#include "gl/audio/audio_path.hpp"
#include "gl/audio/audio_stream.hpp"
#include "gl/audio/mixer.hpp"
#include "gl/audio/stream_source.hpp"
#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

namespace gl::audio {

using StreamFactory = std::function<std::shared_ptr<StreamSource>(
    std::shared_ptr<const gl::assets::Bytes>, StreamFormat, bool, int)>;

class Ambience {
  public:
    Ambience(Mixer& mixer, FileLoader loader, StreamFactory factory = {});
    ~Ambience();

    void apply(const std::vector<gl::assets::LvlEnvSound>& sounds);
    void update(float listener_x, float listener_y, bool day);
    void stop();

  private:
    struct Emitter {
        Mixer::VoiceHandle handle = 0;
        std::uint32_t flags = 0;
        bool muted = false;
    };

    Mixer& mixer_;
    FileLoader loader_;
    StreamFactory factory_;
    std::vector<Emitter> emitters_;
};

} // namespace gl::audio
