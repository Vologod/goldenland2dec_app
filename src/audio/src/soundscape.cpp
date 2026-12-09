#include "gl/audio/soundscape.hpp"
#include "gl/assets/log.hpp"
#include <algorithm>
#include <utility>

namespace gl::audio {

Soundscape::Soundscape(Mixer& mixer, FileLoader loader, StreamFactory factory)
    : mixer_(mixer), loader_(std::move(loader)),
      factory_(factory ? std::move(factory) : StreamFactory(open_stream)) {}

void Soundscape::set_music_volume(float v) {
    music_vol_ = std::clamp(v, 0.0f, 1.0f);
    if (music_handle_ != 0) mixer_.set_gain(music_handle_, music_vol_, 0);
}

void Soundscape::set_ambient_volume(float v) {
    ambient_vol_ = std::clamp(v, 0.0f, 1.0f);
    if (ambient_handle_ != 0) mixer_.set_gain(ambient_handle_, ambient_vol_, 0);
}

void Soundscape::set_fade_ms(std::uint32_t ms) { fade_ms_ = ms; }

void Soundscape::apply(const gl::assets::LvlEnvironment& env, bool day) {
    stop();
    music_name_ = env.music;
    day_name_ = env.day_ambient;
    night_name_ = env.night_ambient;
    day_ = day;
    has_env_ = true;
    start_music();
    start_ambient(day ? day_name_ : night_name_);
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

void Soundscape::start_ambient(const std::string& name) {
    if (name.empty()) return;
    auto resolved = resolve_audio_path(loader_, name);
    if (!resolved) return;
    auto stream = open_resolved(*resolved, true);
    if (!stream) return;
    ambient_handle_ = mixer_.play_stream(std::move(stream), 0.0f);
    if (ambient_handle_ != 0) mixer_.set_gain(ambient_handle_, ambient_vol_, fade_ms_);
}

void Soundscape::set_day_night(bool day) {
    if (!has_env_ || day == day_) return;
    day_ = day;
    const std::string& name = day ? day_name_ : night_name_;
    if (name.empty()) return;
    auto resolved = resolve_audio_path(loader_, name);
    if (!resolved) return;
    auto stream = open_resolved(*resolved, true);
    if (!stream) return;
    if (ambient_handle_ != 0) mixer_.set_gain(ambient_handle_, 0.0f, fade_ms_);
    ambient_handle_ = mixer_.play_stream(std::move(stream), 0.0f);
    if (ambient_handle_ != 0) mixer_.set_gain(ambient_handle_, ambient_vol_, fade_ms_);
}

void Soundscape::update() { mixer_.collect(); }

void Soundscape::stop() {
    if (music_handle_ != 0) {
        mixer_.stop(music_handle_);
        music_handle_ = 0;
    }
    if (ambient_handle_ != 0) {
        mixer_.stop(ambient_handle_);
        ambient_handle_ = 0;
    }
    mixer_.collect();
    music_playing_ = false;
    has_env_ = false;
}

bool Soundscape::music_playing() const { return music_playing_; }

} // namespace gl::audio
