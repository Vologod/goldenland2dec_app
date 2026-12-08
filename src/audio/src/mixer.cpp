#include "gl/audio/mixer.hpp"
#include <algorithm>
#include <cmath>
#include <limits>

namespace gl::audio {
namespace {
float sample_at(const gl::assets::AudioClip& clip, std::size_t frame, int channel) {
    const std::size_t frames = clip.frame_count();
    if (frame >= frames) return 0.0f;
    const std::size_t index = frame * clip.channels +
                              (clip.channels == 1 ? 0 : static_cast<std::size_t>(channel));
    return static_cast<float>(clip.samples[index]);
}
float interpolate(const gl::assets::AudioClip& clip, double pos, int out_channel, int out_channels) {
    const auto base = static_cast<std::size_t>(pos);
    const float frac = static_cast<float>(pos - static_cast<double>(base));
    if (clip.channels == 1) {
        const float a = sample_at(clip, base, 0);
        const float b = sample_at(clip, base + 1, 0);
        return a + (b - a) * frac;
    }
    if (out_channels == 1) {
        const float l0 = sample_at(clip, base, 0), l1 = sample_at(clip, base + 1, 0);
        const float r0 = sample_at(clip, base, 1), r1 = sample_at(clip, base + 1, 1);
        const float l = l0 + (l1 - l0) * frac;
        const float r = r0 + (r1 - r0) * frac;
        return (l + r) * 0.5f;
    }
    const float s0 = sample_at(clip, base, out_channel);
    const float s1 = sample_at(clip, base + 1, out_channel);
    return s0 + (s1 - s0) * frac;
}
std::int16_t clamp16(float value) {
    if (value > 32767.0f) return 32767;
    if (value < -32768.0f) return -32768;
    return static_cast<std::int16_t>(std::lround(value));
}
} // namespace

void Mixer::set_output(int sample_rate, int channels) {
    out_rate_.store(sample_rate > 0 ? sample_rate : 44100, std::memory_order_relaxed);
    const int valid_channels = (channels == 1 || channels == 2) ? channels : 2;
    out_channels_.store(valid_channels, std::memory_order_relaxed);
}
void Mixer::set_master_volume(float v) {
    master_.store(std::clamp(v, 0.0f, 1.0f), std::memory_order_relaxed);
}

void Mixer::play(std::shared_ptr<const gl::assets::AudioClip> clip, float gain) {
    if (!clip || clip->frame_count() == 0) return;
    const int head = head_.load(std::memory_order_relaxed);
    const int next = (head + 1) % kQueueCapacity;
    if (next == tail_.load(std::memory_order_acquire)) return;
    queue_[head].clip = std::move(clip);
    queue_[head].gain = gain;
    head_.store(next, std::memory_order_release);
}

void Mixer::drain_commands() {
    int tail = tail_.load(std::memory_order_relaxed);
    while (tail != head_.load(std::memory_order_acquire)) {
        start_command(queue_[tail]);
        queue_[tail].clip.reset();
        tail = (tail + 1) % kQueueCapacity;
        tail_.store(tail, std::memory_order_release);
    }
}

void Mixer::start_command(const Command& command) {
    if (command.clip) start_voice(command.clip, command.gain);
}

void Mixer::start_voice(const std::shared_ptr<const gl::assets::AudioClip>& clip, float gain) {
    int slot = -1;
    for (int i = 0; i < kMaxVoices; ++i) {
        if (!voices_[i].active) { slot = i; break; }
    }
    if (slot < 0) {
        std::uint64_t oldest = std::numeric_limits<std::uint64_t>::max();
        for (int i = 0; i < kMaxVoices; ++i) {
            if (voices_[i].order < oldest) { oldest = voices_[i].order; slot = i; }
        }
    }
    Voice& voice = voices_[slot];
    voice.clip = clip;
    voice.pos = 0.0;
    voice.gain = gain;
    voice.order = next_order_++;
    voice.active = true;
}

void Mixer::mix(std::int16_t* out, int frames) {
    drain_commands();
    const int out_channels = out_channels_.load(std::memory_order_relaxed);
    const int out_rate = out_rate_.load(std::memory_order_relaxed);
    const float master = master_.load(std::memory_order_relaxed);
    for (int frame = 0; frame < frames; ++frame) {
        float accum[2] = {0.0f, 0.0f};
        for (Voice& voice : voices_) {
            if (!voice.active || !voice.clip) continue;
            const auto& clip = *voice.clip;
            const double step = static_cast<double>(clip.sample_rate) / out_rate;
            for (int ch = 0; ch < out_channels; ++ch)
                accum[ch] += interpolate(clip, voice.pos, ch, out_channels) * voice.gain * master;
            voice.pos += step;
            if (voice.pos >= static_cast<double>(clip.frame_count())) {
                voice.active = false;
                voice.clip.reset();
            }
        }
        for (int ch = 0; ch < out_channels; ++ch)
            out[static_cast<std::size_t>(frame) * out_channels + ch] = clamp16(accum[ch]);
    }
}
} // namespace gl::audio
