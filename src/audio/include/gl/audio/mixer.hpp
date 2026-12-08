#pragma once
#include "gl/assets/audio_clip.hpp"
#include <array>
#include <atomic>
#include <cstdint>
#include <memory>

namespace gl::audio {
class Mixer {
  public:
    void set_output(int sample_rate, int channels);
    void set_master_volume(float v);
    void play(std::shared_ptr<const gl::assets::AudioClip> clip, float gain = 1.0f);
    void mix(std::int16_t* out, int frames);

  private:
    struct Command {
        std::shared_ptr<const gl::assets::AudioClip> clip;
        float gain = 1.0f;
    };
    struct Voice {
        std::shared_ptr<const gl::assets::AudioClip> clip;
        double pos = 0.0;
        float gain = 1.0f;
        std::uint64_t order = 0;
        bool active = false;
    };
    static constexpr int kQueueCapacity = 256;
    static constexpr int kMaxVoices = 32;

    void drain_commands();
    void start_command(const Command& command);
    void start_voice(const std::shared_ptr<const gl::assets::AudioClip>& clip, float gain);

    std::array<Command, kQueueCapacity> queue_{};
    std::atomic<int> head_{0};
    std::atomic<int> tail_{0};
    std::array<Voice, kMaxVoices> voices_{};
    std::uint64_t next_order_ = 0;
    std::atomic<int> out_rate_{44100};
    std::atomic<int> out_channels_{2};
    std::atomic<float> master_{1.0f};
};
} // namespace gl::audio
