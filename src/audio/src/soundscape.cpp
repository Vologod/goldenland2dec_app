#include "gl/audio/soundscape.hpp"
#include "gl/assets/log.hpp"
#include <algorithm>
#include <cmath>
#include <utility>

namespace gl::audio {
namespace {
constexpr std::uint32_t kDayNightFadeMs = 1000;
}

Soundscape::Soundscape(Mixer& mixer, FileLoader loader, StreamFactory factory,
                       ClipProvider clips)
    : mixer_(mixer), loader_(std::move(loader)),
      factory_(factory ? std::move(factory) : StreamFactory(open_stream)),
      clips_(std::move(clips)) {}

void Soundscape::set_music_volume(float v) {
    music_vol_ = std::clamp(v, 0.0f, 1.0f);
    if (music_handle_ != 0) mixer_.set_gain(music_handle_, music_vol_, 0);
}

void Soundscape::set_ambient_volume(float v) {
    ambient_vol_ = std::clamp(v, 0.0f, 1.0f);
    update();
}

void Soundscape::set_fade_ms(std::uint32_t ms) { fade_ms_ = ms; }

void Soundscape::apply(const gl::assets::LvlEnvironment& env, float factor) {
    stop();
    music_name_ = env.music;
    day_name_ = env.day_ambient;
    night_name_ = env.night_ambient;
    day_night_ = std::clamp(factor, 0.0f, 1.0f);
    day_clip_ = clips_ && !day_name_.empty() ? clips_(day_name_) : nullptr;
    night_clip_ = clips_ && !night_name_.empty() ? clips_(night_name_) : nullptr;
    if (!day_name_.empty() && !day_clip_)
        gl::log(gl::LogLevel::warning, "soundscape: day ambience clip missing: " + day_name_);
    if (!night_name_.empty() && !night_clip_)
        gl::log(gl::LogLevel::warning, "soundscape: night ambience clip missing: " + night_name_);
    start_music();
    update();
}

std::shared_ptr<StreamSource> Soundscape::open_resolved(const ResolvedAudio& resolved, bool loop) {
    auto bytes = loader_(resolved.path);
    if (!bytes) {
        gl::log(gl::LogLevel::warning, "soundscape: cannot load audio: " + resolved.path);
        return nullptr;
    }
    auto data = std::make_shared<const gl::assets::Bytes>(std::move(bytes.value()));
    auto stream = factory_(std::move(data), resolved.ogg ? StreamFormat::ogg : StreamFormat::wav,
                           loop, mixer_.output_rate());
    if (!stream) {
        gl::log(gl::LogLevel::warning, "soundscape: cannot open stream: " + resolved.path);
    }
    return stream;
}

void Soundscape::start_music() {
    music_playing_ = false;
    if (music_name_.empty()) {
        gl::log(gl::LogLevel::warning, "soundscape: level has no music");
        return;
    }
    auto resolved = resolve_audio_path(loader_, music_name_);
    if (!resolved) return;
    auto stream = open_resolved(*resolved, true);
    if (!stream) return;
    music_handle_ = mixer_.play_stream(std::move(stream), music_vol_);
    music_playing_ = music_handle_ != 0;
}

void Soundscape::update_ambient(
    Mixer::VoiceHandle& handle,
    const std::shared_ptr<const gl::assets::AudioClip>& clip,
    float target, float& last_gain, bool& pending, bool& fading) {
    target = std::clamp(target, 0.0f, 1.0f);
    if (!clip) {
        if (handle != 0) {
            mixer_.stop(handle);
            handle = 0;
        }
        last_gain = -1.0f;
        pending = false;
        fading = false;
        return;
    }
    const bool active = handle != 0 && mixer_.is_active(handle);
    if (active) pending = false;
    if (target <= 0.0f) {
        if (active && !fading) {
            mixer_.set_gain(handle, 0.0f, kDayNightFadeMs);
            fading = true;
            last_gain = 0.0f;
        } else if (!active && handle != 0) {
            if (pending) mixer_.stop(handle);
            handle = 0;
            pending = false;
            fading = false;
            last_gain = -1.0f;
        }
        return;
    }
    if (handle != 0 && !active) {
        if (pending) return;
        handle = 0;
        last_gain = -1.0f;
    }
    if (handle == 0) {
        handle = mixer_.play(clip, 0.0f, true);
        if (handle == 0) return;
        pending = true;
        fading = false;
        mixer_.set_gain(handle, target, kDayNightFadeMs);
        last_gain = target;
        return;
    }
    if (fading || std::fabs(target - last_gain) > 1e-4f) {
        mixer_.set_gain(handle, target, 0);
        last_gain = target;
        fading = false;
    }
}

void Soundscape::set_day_night(float factor) { day_night_ = std::clamp(factor, 0.0f, 1.0f); }

void Soundscape::set_day_night(bool day) { set_day_night(day ? 1.0f : 0.0f); }

void Soundscape::update() {
    update_ambient(day_handle_, day_clip_, ambient_vol_ * day_night_, day_last_gain_,
                   day_pending_, day_fading_);
    update_ambient(night_handle_, night_clip_, ambient_vol_ * (1.0f - day_night_),
                   night_last_gain_, night_pending_, night_fading_);
    mixer_.collect();
}

void Soundscape::stop() {
    if (music_handle_ != 0) {
        mixer_.stop(music_handle_);
        music_handle_ = 0;
    }
    if (day_handle_ != 0) {
        mixer_.stop(day_handle_);
        day_handle_ = 0;
    }
    if (night_handle_ != 0) {
        mixer_.stop(night_handle_);
        night_handle_ = 0;
    }
    day_clip_.reset();
    night_clip_.reset();
    day_last_gain_ = -1.0f;
    night_last_gain_ = -1.0f;
    day_pending_ = false;
    night_pending_ = false;
    day_fading_ = false;
    night_fading_ = false;
    mixer_.collect();
    music_playing_ = false;
}

bool Soundscape::music_playing() const { return music_playing_; }

} // namespace gl::audio
