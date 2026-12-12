#include "gl/audio/ambience.hpp"
#include "gl/assets/log.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>
#include <random>
#include <string>
#include <utility>

namespace gl::audio {
namespace {
constexpr std::uint64_t kPendingGraceFloorMs = 250;

float default_random01() {
    static thread_local std::mt19937 rng{static_cast<std::uint32_t>(
        std::chrono::steady_clock::now().time_since_epoch().count())};
    static thread_local std::uniform_real_distribution<float> dist(0.0f, 1.0f);
    return dist(rng);
}

std::uint32_t deciseconds_to_ms(std::uint32_t value) {
    constexpr std::uint32_t kMax = std::numeric_limits<std::uint32_t>::max();
    if (value > kMax / 100u) return kMax;
    return value * 100u;
}

bool gate_blocks(std::uint32_t flags, bool day) {
    if ((flags & 0x1u) != 0 && day) return true;
    if ((flags & 0x2u) != 0 && !day) return true;
    return false;
}
} // namespace

Ambience::Ambience(Mixer& mixer, FileLoader loader, StreamFactory factory, RandomFn random)
    : mixer_(mixer), loader_(std::move(loader)),
      factory_(factory ? std::move(factory) : StreamFactory(open_stream)),
      random_(random ? std::move(random) : RandomFn(default_random01)) {}

Ambience::~Ambience() { stop(); }

void Ambience::set_effect_volume(float v) { effect_volume_ = std::clamp(v, 0.0f, 1.0f); }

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
        Emitter emitter;
        emitter.bytes = std::make_shared<const gl::assets::Bytes>(std::move(bytes.value()));
        emitter.format = resolved->ogg ? StreamFormat::ogg : StreamFormat::wav;
        emitter.x = sound.x;
        emitter.y = sound.y;
        emitter.z = sound.z;
        emitter.outer = sound.field7;
        emitter.inner =
            (sound.field6 > 0.0f && sound.field6 < sound.field7) ? sound.field6 : 0.0f;
        emitter.gain = (sound.vol_b > 0.0f) ? std::clamp(sound.vol_b, 0.0f, 1.0f) : 1.0f;
        emitter.flags = sound.c;
        emitter.group = sound.d;
        emitter.loop = (sound.c & 0x80u) != 0;
        if (emitter.loop) {
            emitter.interval_min_ms = 0;
            emitter.interval_span_ms = 0;
        } else {
            emitter.interval_min_ms = deciseconds_to_ms(sound.a);
            if ((sound.c & 0x8u) != 0 && sound.a < sound.b)
                emitter.interval_span_ms = deciseconds_to_ms(sound.b - sound.a);
        }
        emitters_.push_back(std::move(emitter));
    }
}

std::uint64_t Ambience::interval_ms(const Emitter& emitter) {
    std::uint64_t interval = emitter.interval_min_ms;
    if (emitter.interval_span_ms != 0) {
        const float r = std::clamp(random_(), 0.0f, 1.0f);
        interval += static_cast<std::uint64_t>(std::llround(
            static_cast<double>(emitter.interval_span_ms) * static_cast<double>(r)));
    }
    return interval;
}

void Ambience::schedule(Emitter& emitter, std::uint64_t now_ms) {
    const std::uint64_t interval = interval_ms(emitter);
    const std::uint64_t maximum = std::numeric_limits<std::uint64_t>::max();
    emitter.next_ms = (now_ms > maximum - interval) ? maximum : now_ms + interval;
}

bool Ambience::group_cutoff(Emitter& emitter, std::uint64_t now_ms) {
    if (emitter.group == 0) return false;
    std::int64_t min_gap = static_cast<std::int64_t>(now_ms);
    for (const Emitter& other : emitters_) {
        if (other.group != emitter.group) continue;
        const std::int64_t gap = static_cast<std::int64_t>(now_ms) -
                                 static_cast<std::int64_t>(other.next_ms);
        if (gap < min_gap) min_gap = gap;
    }
    if (min_gap <= 60000) return false;
    const float r = std::clamp(random_(), 0.0f, 1.0f);
    const std::uint64_t extra = static_cast<std::uint64_t>(
        std::llround(static_cast<double>(emitter.interval_min_ms) * static_cast<double>(r)));
    emitter.next_ms = now_ms + extra;
    return true;
}

void Ambience::update_mute(Emitter& emitter, bool day) {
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

bool Ambience::service_lifecycle(Emitter& emitter, std::uint64_t now_ms, bool day) {
    if (emitter.handle == 0) return false;
    if (mixer_.is_active(emitter.handle)) {
        emitter.seen_active = true;
        update_mute(emitter, day);
        return true;
    }
    if (emitter.seen_active) {
        emitter.handle = 0;
        return false;
    }
    if (now_ms >= emitter.pending_deadline_ms) {
        mixer_.stop(emitter.handle);
        emitter.handle = 0;
        schedule(emitter, now_ms);
        return true;
    }
    return true;
}

void Ambience::start_emitter(Emitter& emitter, std::uint64_t now_ms, bool day) {
    if (gate_blocks(emitter.flags, day)) {
        emitter.next_ms = 1;
        return;
    }
    if (effect_volume_ <= 0.0f) {
        schedule(emitter, now_ms);
        return;
    }
    auto stream = factory_(emitter.bytes, emitter.format, emitter.loop, mixer_.output_rate());
    if (!stream) {
        gl::log(gl::LogLevel::warning, "ambience: cannot open stream");
        schedule(emitter, now_ms);
        return;
    }
    emitter.handle = mixer_.play_positional_stream(
        std::move(stream), emitter.x, emitter.y, emitter.inner, emitter.outer,
        emitter.gain * effect_volume_, emitter.z);
    if (emitter.handle == 0) {
        schedule(emitter, now_ms);
        return;
    }
    emitter.seen_active = false;
    emitter.muted = false;
    const std::uint64_t grace =
        std::max<std::uint64_t>(emitter.interval_min_ms, kPendingGraceFloorMs);
    const std::uint64_t maximum = std::numeric_limits<std::uint64_t>::max();
    emitter.pending_deadline_ms = (now_ms > maximum - grace) ? maximum : now_ms + grace;
    update_mute(emitter, day);
}

void Ambience::process_groups(std::uint64_t now_ms, bool day) {
    std::vector<std::uint32_t> seen;
    for (const Emitter& emitter : emitters_) {
        if (emitter.group == 0) continue;
        if (std::find(seen.begin(), seen.end(), emitter.group) != seen.end()) continue;
        seen.push_back(emitter.group);
        process_group(emitter.group, now_ms, day);
    }
}

void Ambience::process_group(std::uint32_t group, std::uint64_t now_ms, bool day) {
    std::size_t count = 0;
    bool busy = false;
    for (const Emitter& emitter : emitters_) {
        if (emitter.group != group) continue;
        ++count;
        if (emitter.handle != 0 || emitter.next_ms > prev_ms_) busy = true;
    }
    if (count == 0) return;
    if (busy) {
        for (Emitter& emitter : emitters_) {
            if (emitter.group != group) continue;
            if (prev_ms_ < emitter.next_ms && emitter.next_ms <= now_ms)
                start_emitter(emitter, now_ms, day);
        }
        return;
    }
    const float r = std::clamp(random_(), 0.0f, 1.0f);
    const std::size_t vote = static_cast<std::size_t>(
        std::nearbyint(static_cast<double>(count) * static_cast<double>(r)));
    std::size_t eligible = 0;
    for (Emitter& emitter : emitters_) {
        if (emitter.group != group) continue;
        if (gate_blocks(emitter.flags, day)) continue;
        if (eligible != vote) {
            ++eligible;
            continue;
        }
        if (emitter.next_ms > now_ms) return;
        if (emitter.next_ms < prev_ms_) {
            if (!group_cutoff(emitter, now_ms)) schedule(emitter, now_ms);
            return;
        }
        start_emitter(emitter, now_ms, day);
        return;
    }
}

void Ambience::update(float listener_x, float listener_y, bool day, std::uint64_t now_ms) {
    update(listener_x, listener_y, 0.0f, day, now_ms);
}

void Ambience::update(float listener_x, float listener_y, float listener_z, bool day,
                      std::uint64_t now_ms) {
    Mixer::Listener listener;
    listener.x = listener_x;
    listener.y = listener_y;
    listener.z = listener_z;
    update(listener, day, now_ms);
}

void Ambience::update(const Mixer::Listener& listener, bool day, std::uint64_t now_ms) {
    mixer_.set_listener(listener);
    if (!have_prev_) {
        have_prev_ = true;
        prev_ms_ = now_ms;
        for (Emitter& emitter : emitters_) {
            if (emitter.group != 0)
                emitter.next_ms = now_ms;
            else
                schedule(emitter, now_ms);
        }
        mixer_.collect();
        return;
    }
    for (Emitter& emitter : emitters_) {
        if (emitter.group == 0) continue;
        service_lifecycle(emitter, now_ms, day);
    }
    for (Emitter& emitter : emitters_) {
        if (emitter.group != 0) continue;
        if (service_lifecycle(emitter, now_ms, day)) continue;
        if (emitter.next_ms > now_ms) continue;
        if (emitter.next_ms < prev_ms_) {
            schedule(emitter, now_ms);
            continue;
        }
        start_emitter(emitter, now_ms, day);
    }
    process_groups(now_ms, day);
    prev_ms_ = now_ms;
    mixer_.collect();
}

void Ambience::stop() {
    for (const Emitter& emitter : emitters_) mixer_.stop(emitter.handle);
    emitters_.clear();
    mixer_.collect();
    prev_ms_ = 0;
    have_prev_ = false;
}

} // namespace gl::audio
