#pragma once
#include "gl/assets/audio_clip.hpp"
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

using ClipProvider =
    std::function<std::shared_ptr<const gl::assets::AudioClip>(std::string_view)>;

class Soundscape {
  public:
    Soundscape(Mixer& mixer, FileLoader loader, StreamFactory factory = {},
               ClipProvider clips = {});

    void set_music_volume(float v);
    void set_ambient_volume(float v);
    void set_fade_ms(std::uint32_t ms);
    void apply(const gl::assets::LvlEnvironment& env, float day_night_factor);
    void set_day_night(float factor);
    void set_day_night(bool day);
    void update();
    void stop();
    bool music_playing() const;

  private:
    void start_music();
    void update_ambient(Mixer::VoiceHandle& handle,
                        const std::shared_ptr<const gl::assets::AudioClip>& clip,
                        float target, float& last_gain, bool& pending, bool& fading);
    std::shared_ptr<StreamSource> open_resolved(const ResolvedAudio& resolved, bool loop);

    Mixer& mixer_;
    FileLoader loader_;
    StreamFactory factory_;
    ClipProvider clips_;

    std::string music_name_;
    std::string day_name_;
    std::string night_name_;

    bool music_playing_ = false;

    float music_vol_ = 1.0f;
    float ambient_vol_ = 1.0f;
    std::uint32_t fade_ms_ = 300;

    Mixer::VoiceHandle music_handle_ = 0;

    std::shared_ptr<const gl::assets::AudioClip> day_clip_;
    std::shared_ptr<const gl::assets::AudioClip> night_clip_;
    Mixer::VoiceHandle day_handle_ = 0;
    Mixer::VoiceHandle night_handle_ = 0;
    float day_last_gain_ = -1.0f;
    float night_last_gain_ = -1.0f;
    bool day_pending_ = false;
    bool night_pending_ = false;
    bool day_fading_ = false;
    bool night_fading_ = false;
    float day_night_ = 1.0f;
};

} // namespace gl::audio
