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
    if (!std::isfinite(value)) return value > 0.0f ? 32767 : (value < 0.0f ? -32768 : 0);
    if (value > 32767.0f) return 32767;
    if (value < -32768.0f) return -32768;
    return static_cast<std::int16_t>(std::lround(value));
}

constexpr float kPi = 3.14159265358979323846f;
constexpr float kHalfPi = kPi * 0.5f;
constexpr float kNearThreshold = 2.5f;
constexpr float kNearScale = 5.0f;

inline float wrap_pi(float a) {
    while (a > kPi) a -= 2.0f * kPi;
    while (a <= -kPi) a += 2.0f * kPi;
    return a;
}

void pan_tangent(float azimuth, float w, float& gain_left, float& gain_right) {
    const float angle[2] = {-kHalfPi, kHalfPi};
    const float d[2] = {wrap_pi(azimuth - angle[0]), wrap_pi(azimuth - angle[1])};
    int neg = -1, pos = -1;
    float a = 1e9f, b = 1e9f;
    for (int i = 0; i < 2; ++i) {
        if (d[i] <= 0.0f && -d[i] < a) { a = -d[i]; neg = i; }
        if (d[i] >= 0.0f && d[i] < b) { b = d[i]; pos = i; }
    }
    if (a < 1e-5f) {
        if (neg == 0) gain_left += w; else if (neg == 1) gain_right += w;
    } else if (b < 1e-5f) {
        if (pos == 0) gain_left += w; else if (pos == 1) gain_right += w;
    } else {
        const float t = std::tan((a / (a + b)) * kHalfPi);
        const float gn = w / (1.0f + t);
        const float gp = w * t / (1.0f + t);
        if (neg == 0) gain_left += gn; else if (neg == 1) gain_right += gn;
        if (pos == 0) gain_left += gp; else if (pos == 1) gain_right += gp;
    }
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
int Mixer::output_rate() const { return out_rate_.load(std::memory_order_relaxed); }
int Mixer::output_channels() const { return out_channels_.load(std::memory_order_relaxed); }
void Mixer::set_listener(float world_x, float world_y) {
    set_listener(world_x, world_y, 0.0f);
}

void Mixer::set_listener(float world_x, float world_y, float world_z) {
    Listener listener;
    listener.x = world_x;
    listener.y = world_y;
    listener.z = world_z;
    set_listener(listener);
}

void Mixer::set_listener(const Listener& listener) {
    listener_x_.store(listener.x, std::memory_order_relaxed);
    listener_y_.store(listener.y, std::memory_order_relaxed);
    listener_z_.store(listener.z, std::memory_order_relaxed);
    listener_front_x_.store(listener.front_x, std::memory_order_relaxed);
    listener_front_y_.store(listener.front_y, std::memory_order_relaxed);
    listener_front_z_.store(listener.front_z, std::memory_order_relaxed);
    listener_top_x_.store(listener.top_x, std::memory_order_relaxed);
    listener_top_y_.store(listener.top_y, std::memory_order_relaxed);
    listener_top_z_.store(listener.top_z, std::memory_order_relaxed);
    listener_rolloff_.store(listener.rolloff, std::memory_order_relaxed);
}

bool Mixer::is_active(VoiceHandle handle) const {
    if (handle == 0) return false;
    for (const Voice& voice : voices_)
        if (voice.active.load(std::memory_order_acquire) && voice.handle == handle) return true;
    return false;
}

Mixer::VoiceHandle Mixer::allocate_handle() {
    const VoiceHandle handle = next_handle_;
    ++next_handle_;
    if (next_handle_ == 0) next_handle_ = 1;
    return handle;
}

bool Mixer::push_command(Command command) {
    const int head = head_.load(std::memory_order_relaxed);
    const int next = (head + 1) % kQueueCapacity;
    if (next == tail_.load(std::memory_order_acquire)) return false;
    queue_[head] = std::move(command);
    head_.store(next, std::memory_order_release);
    return true;
}

Mixer::VoiceHandle Mixer::play(std::shared_ptr<const gl::assets::AudioClip> clip, float gain,
                               bool loop) {
    if (!clip || clip->frame_count() == 0) return 0;
    const VoiceHandle handle = allocate_handle();
    Command command;
    command.kind = CommandKind::start_clip;
    command.handle = handle;
    command.clip = std::move(clip);
    command.gain = gain;
    command.loop = loop;
    if (!push_command(std::move(command))) return 0;
    return handle;
}

Mixer::VoiceHandle Mixer::play_stream(std::shared_ptr<StreamSource> stream, float gain) {
    if (!stream) return 0;
    const VoiceHandle handle = allocate_handle();
    Command command;
    command.kind = CommandKind::start_stream;
    command.handle = handle;
    command.stream = std::move(stream);
    command.gain = gain;
    if (!push_command(std::move(command))) return 0;
    return handle;
}

Mixer::VoiceHandle Mixer::play_positional_stream(std::shared_ptr<StreamSource> stream,
                                                  float world_x, float world_y,
                                                  float inner_radius, float outer_radius,
                                                  float gain, float world_z) {
    if (!stream) return 0;
    const VoiceHandle handle = allocate_handle();
    Command command;
    command.kind = CommandKind::start_positional;
    command.handle = handle;
    command.stream = std::move(stream);
    command.gain = gain;
    command.world_x = world_x;
    command.world_y = world_y;
    command.inner_radius = inner_radius;
    command.outer_radius = outer_radius;
    command.world_z = world_z;
    if (!push_command(std::move(command))) return 0;
    return handle;
}

void Mixer::stop(VoiceHandle handle) {
    if (handle == 0) return;
    Command command;
    command.kind = CommandKind::stop;
    command.handle = handle;
    push_command(std::move(command));
}

void Mixer::set_gain(VoiceHandle handle, float gain, std::uint32_t fade_ms) {
    if (handle == 0) return;
    Command command;
    command.kind = CommandKind::set_gain;
    command.handle = handle;
    command.gain = gain;
    command.fade_ms = fade_ms;
    push_command(std::move(command));
}

void Mixer::set_mute(VoiceHandle handle, bool muted) {
    if (handle == 0) return;
    Command command;
    command.kind = CommandKind::set_mute;
    command.handle = handle;
    command.muted = muted;
    push_command(std::move(command));
}

void Mixer::drain_commands() {
    int tail = tail_.load(std::memory_order_relaxed);
    while (tail != head_.load(std::memory_order_acquire)) {
        if (!apply_command(queue_[tail])) break;
        queue_[tail].clip.reset();
        queue_[tail].stream.reset();
        tail = (tail + 1) % kQueueCapacity;
        tail_.store(tail, std::memory_order_release);
    }
}

bool Mixer::apply_command(const Command& command) {
    switch (command.kind) {
    case CommandKind::start_clip: return start_voice_clip(command);
    case CommandKind::start_stream: return start_voice_stream(command);
    case CommandKind::start_positional: return start_voice_positional(command);
    case CommandKind::stop: {
        Voice* voice = find_voice(command.handle);
        if (voice) deactivate_voice(*voice);
        return true;
    }
    case CommandKind::set_gain: {
        Voice* voice = find_voice(command.handle);
        if (!voice) return true;
        voice->target = command.gain;
        if (command.fade_ms == 0) {
            voice->gain = command.gain;
            voice->fade_step = 0.0f;
        } else {
            const long long rate = out_rate_.load(std::memory_order_relaxed);
            const long long frames =
                std::max<long long>(1, static_cast<long long>(command.fade_ms) * rate / 1000);
            voice->fade_step = (command.gain - voice->gain) / static_cast<float>(frames);
        }
        return true;
    }
    case CommandKind::set_mute: {
        Voice* voice = find_voice(command.handle);
        if (voice) voice->mute = command.muted ? 0.0f : 1.0f;
        return true;
    }
    }
    return true;
}

Mixer::Voice* Mixer::find_voice(VoiceHandle handle) {
    if (handle == 0) return nullptr;
    for (Voice& voice : voices_)
        if (voice.active && voice.handle == handle) return &voice;
    return nullptr;
}

Mixer::Voice* Mixer::choose_slot() {
    for (Voice& voice : voices_)
        if (!voice.active && voice.stream) retire_stream(voice.stream);
    for (Voice& voice : voices_)
        if (!voice.active && !voice.stream) return &voice;
    int oldest = -1;
    std::uint64_t best = std::numeric_limits<std::uint64_t>::max();
    for (int i = 0; i < kMaxVoices; ++i)
        if (voices_[i].active && voices_[i].order < best) {
            best = voices_[i].order;
            oldest = i;
        }
    if (oldest >= 0 && release_stream(voices_[oldest])) {
        voices_[oldest].active = false;
        voices_[oldest].clip.reset();
        return &voices_[oldest];
    }
    for (int i = 0; i < kMaxVoices; ++i) {
        if (i == oldest || !voices_[i].active) continue;
        if (release_stream(voices_[i])) {
            voices_[i].active = false;
            voices_[i].clip.reset();
            return &voices_[i];
        }
    }
    return nullptr;
}

bool Mixer::start_voice_clip(const Command& command) {
    Voice* voice = choose_slot();
    if (!voice) return false;
    voice->handle = command.handle;
    voice->clip = command.clip;
    voice->stream.reset();
    voice->pos = 0.0;
    voice->gain = command.gain;
    voice->target = command.gain;
    voice->mute = 1.0f;
    voice->fade_step = 0.0f;
    voice->loop = command.loop;
    voice->positional = false;
    voice->order = next_order_++;
    voice->active = true;
    return true;
}

bool Mixer::start_voice_stream(const Command& command) {
    Voice* voice = choose_slot();
    if (!voice) return false;
    voice->handle = command.handle;
    voice->clip.reset();
    voice->stream = command.stream;
    voice->pos = 0.0;
    voice->gain = command.gain;
    voice->target = command.gain;
    voice->mute = 1.0f;
    voice->fade_step = 0.0f;
    voice->loop = false;
    voice->positional = false;
    voice->order = next_order_++;
    voice->active = true;
    return true;
}

bool Mixer::start_voice_positional(const Command& command) {
    Voice* voice = choose_slot();
    if (!voice) return false;
    voice->handle = command.handle;
    voice->clip.reset();
    voice->stream = command.stream;
    voice->pos = 0.0;
    voice->gain = 1.0f;
    voice->target = 1.0f;
    voice->mute = 1.0f;
    voice->fade_step = 0.0f;
    voice->loop = false;
    voice->positional = true;
    voice->world_x = command.world_x;
    voice->world_y = command.world_y;
    voice->world_z = command.world_z;
    voice->inner_radius = command.inner_radius;
    voice->outer_radius = command.outer_radius;
    voice->base_gain = command.gain;
    voice->order = next_order_++;
    voice->active = true;
    return true;
}

void Mixer::advance_fade(Voice& voice) {
    if (voice.fade_step == 0.0f) return;
    voice.gain += voice.fade_step;
    if (voice.fade_step > 0.0f) {
        if (voice.gain >= voice.target) {
            voice.gain = voice.target;
            voice.fade_step = 0.0f;
        }
    } else if (voice.gain <= voice.target) {
        voice.gain = voice.target;
        voice.fade_step = 0.0f;
    }
}

bool Mixer::retire_stream(std::shared_ptr<StreamSource>& stream) {
    if (!stream) return true;
    const int head = retired_head_.load(std::memory_order_relaxed);
    const int next = (head + 1) % kRetiredCapacity;
    if (next == retired_tail_.load(std::memory_order_acquire)) return false;
    retired_[head] = std::move(stream);
    stream.reset();
    retired_head_.store(next, std::memory_order_release);
    return true;
}

bool Mixer::release_stream(Voice& voice) {
    if (!voice.stream) return true;
    voice.stream->request_stop();
    return retire_stream(voice.stream);
}

void Mixer::deactivate_voice(Voice& voice) {
    if (!voice.active) return;
    voice.active = false;
    if (voice.stream) {
        voice.stream->request_stop();
        retire_stream(voice.stream);
    }
    voice.clip.reset();
}

void Mixer::collect() {
    int tail = retired_tail_.load(std::memory_order_relaxed);
    while (tail != retired_head_.load(std::memory_order_acquire)) {
        retired_[tail].reset();
        tail = (tail + 1) % kRetiredCapacity;
        retired_tail_.store(tail, std::memory_order_release);
    }
}

void Mixer::mix(std::int16_t* out, int frames) {
    for (Voice& voice : voices_)
        if (!voice.active && voice.stream) retire_stream(voice.stream);
    drain_commands();

    const int out_channels = out_channels_.load(std::memory_order_relaxed);
    const int out_rate = out_rate_.load(std::memory_order_relaxed);
    const float master = master_.load(std::memory_order_relaxed);
    const float listener_rolloff = listener_rolloff_.load(std::memory_order_relaxed);
    const float listener_x = listener_x_.load(std::memory_order_relaxed);
    const float listener_y = listener_y_.load(std::memory_order_relaxed);
    const float listener_z = listener_z_.load(std::memory_order_relaxed);
    const float front_x = listener_front_x_.load(std::memory_order_relaxed);
    const float front_y = listener_front_y_.load(std::memory_order_relaxed);
    const float front_z = listener_front_z_.load(std::memory_order_relaxed);
    const float top_x = listener_top_x_.load(std::memory_order_relaxed);
    const float top_y = listener_top_y_.load(std::memory_order_relaxed);
    const float top_z = listener_top_z_.load(std::memory_order_relaxed);
    float right_x = top_y * front_z - top_z * front_y;
    float right_y = top_z * front_x - top_x * front_z;
    float right_z = top_x * front_y - top_y * front_x;
    const float right_len = std::sqrt(right_x * right_x + right_y * right_y + right_z * right_z);
    if (right_len > 1e-6f) {
        right_x /= right_len;
        right_y /= right_len;
        right_z /= right_len;
    } else {
        right_x = 1.0f;
        right_y = 0.0f;
        right_z = 0.0f;
    }

    int done = 0;
    while (done < frames) {
        const int chunk = std::min(kMaxChunk, frames - done);
        const int accum_len = chunk * out_channels;
        for (int i = 0; i < accum_len; ++i) accum_[i] = 0.0f;

        for (Voice& voice : voices_) {
            if (!voice.active) continue;
            if (voice.stream) {
                int got = voice.stream->pull(scratch_.data(), chunk);
                if (got > chunk) got = chunk;
                if (got < 0) got = 0;
                float gain_left = voice.gain * voice.mute;
                float gain_right = voice.gain * voice.mute;
                if (voice.positional) {
                    const float dx = voice.world_x - listener_x;
                    const float dy = voice.world_y - listener_y;
                    const float dz = voice.world_z - listener_z;
                    const float distance = std::sqrt(dx * dx + dy * dy + dz * dz);
                    const float min_distance =
                        voice.inner_radius > 0.0f ? voice.inner_radius : 1.0f;
                    float att = 0.0f;
                    if (voice.outer_radius > 0.0f && distance <= voice.outer_radius) {
                        if (distance <= min_distance || listener_rolloff <= 0.0f) {
                            att = 1.0f;
                        } else {
                            att = min_distance /
                                  (min_distance +
                                   listener_rolloff * (distance - min_distance));
                        }
                    }
                    if (voice.outer_radius > 0.0f) {
                        const float x_ms = dx * right_x + dy * right_y + dz * right_z;
                        const float z_ms = dx * front_x + dy * front_y + dz * front_z;
                        const float r = std::sqrt(x_ms * x_ms + z_ms * z_ms);
                        const float amp = att * voice.base_gain * voice.gain * voice.mute;
                        float pan_l = 0.0f, pan_r = 0.0f;
                        if (std::fabs(x_ms) < 1e-5f && std::fabs(z_ms) < 1e-5f) {
                            pan_l = 0.5f;
                            pan_r = 0.5f;
                        } else {
                            float w = 1.0f;
                            const bool near = std::fabs(x_ms) < kNearThreshold &&
                                              std::fabs(z_ms) < kNearThreshold &&
                                              r < kNearThreshold;
                            if (near) w = r / kNearScale + 0.5f;
                            const float azimuth = std::atan2(x_ms, z_ms);
                            pan_tangent(azimuth, w, pan_l, pan_r);
                            if (near) pan_tangent(azimuth + kPi, 1.0f - w, pan_l, pan_r);
                        }
                        gain_left = amp * pan_l;
                        gain_right = amp * pan_r;
                    } else {
                        gain_left = 0.0f;
                        gain_right = 0.0f;
                    }
                }
                bool faded_out = false;
                for (int f = 0; f < chunk; ++f) {
                    if (f < got) {
                        const float left = static_cast<float>(scratch_[f * 2]);
                        const float right = static_cast<float>(scratch_[f * 2 + 1]);
                        if (out_channels == 1) {
                            accum_[f] += (left * gain_left + right * gain_right) * 0.5f;
                        } else {
                            accum_[f * 2] += left * gain_left;
                            accum_[f * 2 + 1] += right * gain_right;
                        }
                    }
                    advance_fade(voice);
                    if (voice.target == 0.0f && voice.gain == 0.0f) faded_out = true;
                }
                if (faded_out || (voice.stream->finished() && got == 0))
                    deactivate_voice(voice);
            } else if (voice.clip) {
                const auto& clip = *voice.clip;
                const std::size_t count = clip.frame_count();
                const double step = static_cast<double>(clip.sample_rate) / out_rate;
                for (int f = 0; f < chunk; ++f) {
                    for (int ch = 0; ch < out_channels; ++ch)
                        accum_[f * out_channels + ch] +=
                            interpolate(clip, voice.pos, ch, out_channels) * voice.gain *
                            voice.mute;
                    advance_fade(voice);
                    voice.pos += step;
                    if (voice.loop) {
                        if (count > 0)
                            while (voice.pos >= static_cast<double>(count))
                                voice.pos -= static_cast<double>(count);
                    } else if (voice.pos >= static_cast<double>(count)) {
                        deactivate_voice(voice);
                        break;
                    }
                    if (voice.target == 0.0f && voice.gain == 0.0f) {
                        deactivate_voice(voice);
                        break;
                    }
                }
            }
        }

        for (int f = 0; f < chunk; ++f)
            for (int ch = 0; ch < out_channels; ++ch) {
                const float value = accum_[f * out_channels + ch] * master;
                out[static_cast<std::size_t>(done + f) * out_channels + ch] = clamp16(value);
            }
        done += chunk;
    }
}
} // namespace gl::audio
