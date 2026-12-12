#pragma once
#include "gl/assets/audio_clip.hpp"
#include "gl/audio/stream_source.hpp"
#include <array>
#include <atomic>
#include <cstdint>
#include <memory>

namespace gl::audio {
class Mixer {
  public:
    using VoiceHandle = std::uint32_t;

    struct Listener {
        float x = 0.0f, y = 0.0f, z = 0.0f;
        float front_x = 0.0f, front_y = -1.0f, front_z = 0.0f;
        float top_x = 0.0f, top_y = 0.0f, top_z = 1.0f;
        float rolloff = 1.0f;
    };

    void set_output(int sample_rate, int channels);
    void set_master_volume(float v);
    VoiceHandle play(std::shared_ptr<const gl::assets::AudioClip> clip, float gain = 1.0f,
                     bool loop = false);
    VoiceHandle play_stream(std::shared_ptr<StreamSource> stream, float gain = 1.0f);
    VoiceHandle play_positional_stream(std::shared_ptr<StreamSource> stream, float world_x,
                                       float world_y, float inner_radius, float outer_radius,
                                       float gain = 1.0f, float world_z = 0.0f);
    void set_listener(float world_x, float world_y);
    void set_listener(float world_x, float world_y, float world_z);
    void set_listener(const Listener& listener);
    void stop(VoiceHandle handle);
    void set_gain(VoiceHandle handle, float gain, std::uint32_t fade_ms = 0);
    void set_mute(VoiceHandle handle, bool muted);
    bool is_active(VoiceHandle handle) const;
    void collect();
    void mix(std::int16_t* out, int frames);
    int output_rate() const;
    int output_channels() const;

  private:
    enum class CommandKind {
        start_clip,
        start_stream,
        start_positional,
        stop,
        set_gain,
        set_mute
    };
    struct Command {
        CommandKind kind = CommandKind::start_clip;
        VoiceHandle handle = 0;
        std::shared_ptr<const gl::assets::AudioClip> clip;
        std::shared_ptr<StreamSource> stream;
        float gain = 1.0f;
        float world_x = 0.0f;
        float world_y = 0.0f;
        float world_z = 0.0f;
        float inner_radius = 0.0f;
        float outer_radius = 0.0f;
        std::uint32_t fade_ms = 0;
        bool loop = false;
        bool muted = false;
    };
    struct Voice {
        VoiceHandle handle = 0;
        std::shared_ptr<const gl::assets::AudioClip> clip;
        std::shared_ptr<StreamSource> stream;
        double pos = 0.0;
        float gain = 1.0f;
        float target = 1.0f;
        float mute = 1.0f;
        float fade_step = 0.0f;
        bool loop = false;
        std::atomic<bool> active{false};
        bool positional = false;
        float world_x = 0.0f;
        float world_y = 0.0f;
        float world_z = 0.0f;
        float inner_radius = 0.0f;
        float outer_radius = 0.0f;
        float base_gain = 1.0f;
        std::uint64_t order = 0;
    };
    static constexpr int kQueueCapacity = 256;
    static constexpr int kMaxVoices = 32;
    static constexpr int kMaxChunk = 1024;
    static constexpr int kRetiredCapacity = 256;

    bool push_command(Command command);
    void drain_commands();
    bool apply_command(const Command& command);
    bool start_voice_clip(const Command& command);
    bool start_voice_stream(const Command& command);
    bool start_voice_positional(const Command& command);
    Voice* find_voice(VoiceHandle handle);
    Voice* choose_slot();
    void deactivate_voice(Voice& voice);
    bool release_stream(Voice& voice);
    bool retire_stream(std::shared_ptr<StreamSource>& stream);
    void advance_fade(Voice& voice);
    VoiceHandle allocate_handle();

    std::array<Command, kQueueCapacity> queue_{};
    std::atomic<int> head_{0};
    std::atomic<int> tail_{0};
    std::array<Voice, kMaxVoices> voices_{};
    std::uint64_t next_order_ = 0;
    std::atomic<int> out_rate_{44100};
    std::atomic<int> out_channels_{2};
    std::atomic<float> master_{1.0f};
    std::atomic<float> listener_x_{0.0f};
    std::atomic<float> listener_y_{0.0f};
    std::atomic<float> listener_z_{0.0f};
    std::atomic<float> listener_front_x_{0.0f};
    std::atomic<float> listener_front_y_{-1.0f};
    std::atomic<float> listener_front_z_{0.0f};
    std::atomic<float> listener_top_x_{0.0f};
    std::atomic<float> listener_top_y_{0.0f};
    std::atomic<float> listener_top_z_{1.0f};
    std::atomic<float> listener_rolloff_{1.0f};

    std::array<std::int16_t, kMaxChunk * 2> scratch_{};
    std::array<float, kMaxChunk * 2> accum_{};

    std::array<std::shared_ptr<StreamSource>, kRetiredCapacity> retired_{};
    std::atomic<int> retired_head_{0};
    std::atomic<int> retired_tail_{0};

    VoiceHandle next_handle_ = 1;
};
} // namespace gl::audio
