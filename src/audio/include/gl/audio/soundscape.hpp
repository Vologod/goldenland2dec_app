#pragma once
#include "gl/assets/bytes.hpp"
#include "gl/assets/lvl.hpp"
#include "gl/audio/audio_path.hpp"
#include "gl/audio/audio_stream.hpp"
#include "gl/audio/mixer.hpp"
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>

namespace gl::audio {

using StreamFactory = std::function<std::shared_ptr<StreamSource>(
    std::shared_ptr<const gl::assets::Bytes>, StreamFormat, bool, int)>;

class Soundscape {
  public:
    Soundscape(Mixer& mixer, FileLoader loader, StreamFactory factory = {});

    void set_music_volume(float v);
    void set_ambient_volume(float v);
    void set_fade_ms(std::uint32_t ms);
    void apply(const gl::assets::LvlEnvironment& env, bool day);
    void set_day_night(bool day);
    void update();
    void stop();
    bool music_playing() const;

  private:
    void start_music();
    void start_ambient(const std::string& name);
    std::shared_ptr<StreamSource> open_resolved(const ResolvedAudio& resolved, bool loop);

    Mixer& mixer_;
    FileLoader loader_;
    StreamFactory factory_;

    std::string music_name_;
    std::string day_name_;
    std::string night_name_;

    bool day_ = true;
    bool has_env_ = false;
    bool music_playing_ = false;

    float music_vol_ = 1.0f;
    float ambient_vol_ = 1.0f;
    std::uint32_t fade_ms_ = 300;

    Mixer::VoiceHandle music_handle_ = 0;
    Mixer::VoiceHandle ambient_handle_ = 0;
};

} // namespace gl::audio
