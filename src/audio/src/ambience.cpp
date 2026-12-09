#include "gl/audio/ambience.hpp"
#include "gl/assets/log.hpp"
#include <algorithm>
#include <string>
#include <utility>

namespace gl::audio {

Ambience::Ambience(Mixer& mixer, FileLoader loader, StreamFactory factory)
    : mixer_(mixer), loader_(std::move(loader)),
      factory_(factory ? std::move(factory) : StreamFactory(open_stream)) {}

Ambience::~Ambience() { stop(); }

void Ambience::apply(const std::vector<gl::assets::LvlEnvSound>& sounds) {
    stop();
    for (const auto& sound : sounds) {
        if (sound.path.empty() || sound.field7 <= 0.0f) continue;
        auto resolved = resolve_audio_path(loader_, sound.path);
        if (!resolved) continue;
        auto bytes = loader_(resolved->path);
        if (!bytes) {
            gl::log(gl::LogLevel::warning, "ambience: cannot load audio: " + resolved->path);
            continue;
        }
        auto data = std::make_shared<const gl::assets::Bytes>(std::move(bytes.value()));
        auto stream = factory_(std::move(data),
                               resolved->ogg ? StreamFormat::ogg : StreamFormat::wav, true,
                               mixer_.output_rate());
        if (!stream) {
            gl::log(gl::LogLevel::warning, "ambience: cannot open stream: " + resolved->path);
            continue;
        }
        const float volume = (sound.vol_a > 0.0f) ? std::clamp(sound.vol_a, 0.0f, 1.0f) : 1.0f;
        float inner = (sound.field6 > 0.0f) ? sound.field6 : 0.0f;
        if (inner >= sound.field7) inner = 0.0f;
        const Mixer::VoiceHandle handle = mixer_.play_positional_stream(
            std::move(stream), sound.x, sound.y, inner, sound.field7, volume);
        if (handle == 0) continue;
        emitters_.push_back(Emitter{handle, sound.c, false});
    }
}

void Ambience::update(float listener_x, float listener_y, bool day) {
    mixer_.set_listener(listener_x, listener_y);
    for (Emitter& emitter : emitters_) {
        const bool night_only = (emitter.flags & 0x1u) != 0;
        const bool day_only = (emitter.flags & 0x2u) != 0;
        bool muted = false;
        if (day_only) {
            muted = !day;
        } else if (night_only) {
            muted = day;
        }
        if (muted != emitter.muted) {
            mixer_.set_mute(emitter.handle, muted);
            emitter.muted = muted;
        }
    }
    mixer_.collect();
}

void Ambience::stop() {
    for (const Emitter& emitter : emitters_) mixer_.stop(emitter.handle);
    emitters_.clear();
    mixer_.collect();
}

} // namespace gl::audio
