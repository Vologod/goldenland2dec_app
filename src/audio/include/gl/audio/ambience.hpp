#pragma once
#include "gl/assets/bytes.hpp"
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
using RandomFn = std::function<float()>;

class Ambience {
  public:
    Ambience(Mixer& mixer, FileLoader loader, StreamFactory factory = {}, RandomFn random = {});
    ~Ambience();

    void set_effect_volume(float v);
    void apply(const std::vector<gl::assets::LvlEnvSound>& sounds);
    void update(float listener_x, float listener_y, bool day, std::uint64_t now_ms);
    void update(float listener_x, float listener_y, float listener_z, bool day,
                std::uint64_t now_ms);
    void update(const Mixer::Listener& listener, bool day, std::uint64_t now_ms);
    void stop();

  private:
    struct Emitter {
        Mixer::VoiceHandle handle = 0;
        std::shared_ptr<const gl::assets::Bytes> bytes;
        StreamFormat format = StreamFormat::wav;
        float x = 0.0f, y = 0.0f, inner = 0.0f, outer = 0.0f, gain = 1.0f;
        float z = 0.0f;
        std::uint32_t flags = 0;
        std::uint32_t group = 0;
        std::uint32_t interval_min_ms = 0;
        std::uint32_t interval_span_ms = 0;
        std::uint64_t next_ms = 0;
        std::uint64_t pending_deadline_ms = 0;
        bool loop = false;
        bool muted = false;
        bool seen_active = false;
    };

    std::uint64_t interval_ms(const Emitter& emitter);
    void schedule(Emitter& emitter, std::uint64_t now_ms);
    bool group_cutoff(Emitter& emitter, std::uint64_t now_ms);
    void update_mute(Emitter& emitter, bool day);

    bool service_lifecycle(Emitter& emitter, std::uint64_t now_ms, bool day);
    void start_emitter(Emitter& emitter, std::uint64_t now_ms, bool day);
    void process_groups(std::uint64_t now_ms, bool day);
    void process_group(std::uint32_t group, std::uint64_t now_ms, bool day);

    Mixer& mixer_;
    FileLoader loader_;
    StreamFactory factory_;
    RandomFn random_;
    float effect_volume_ = 1.0f;
    std::vector<Emitter> emitters_;
    std::uint64_t prev_ms_ = 0;
    bool have_prev_ = false;
};

} // namespace gl::audio
