#include <doctest/doctest.h>
#include "gl/audio/mixer.hpp"
#include "gl/audio/stream_source.hpp"
#include <cmath>
#include <cstdint>
#include <memory>
#include <thread>
#include <vector>

using namespace gl::audio;
using gl::assets::AudioClip;

namespace {
std::shared_ptr<const AudioClip> make_clip(std::uint32_t rate, std::uint16_t channels,
                                           std::vector<std::int16_t> samples) {
    auto clip = std::make_shared<AudioClip>();
    clip->sample_rate = rate;
    clip->channels = channels;
    clip->samples = std::move(samples);
    return clip;
}
std::vector<std::int16_t> run(Mixer& mixer, int frames) {
    std::vector<std::int16_t> out(static_cast<std::size_t>(frames) * 2, 0);
    mixer.mix(out.data(), frames);
    return out;
}

struct StreamLife {
    bool stopped = false;
    bool destroyed = false;
    std::thread::id dtor_thread;
};

class FakeStream : public StreamSource {
  public:
    explicit FakeStream(std::shared_ptr<StreamLife> life, std::int16_t left = 1000,
                        std::int16_t right = 1000)
        : life_(std::move(life)), left_(left), right_(right) {}
    ~FakeStream() override {
        life_->destroyed = true;
        life_->dtor_thread = std::this_thread::get_id();
    }
    int pull(std::int16_t* out, int frames) override {
        for (int f = 0; f < frames; ++f) {
            out[f * 2] = left_;
            out[f * 2 + 1] = right_;
        }
        return frames;
    }
    bool finished() const override { return false; }
    void request_stop() override { life_->stopped = true; }

  private:
    std::shared_ptr<StreamLife> life_;
    std::int16_t left_;
    std::int16_t right_;
};
} // namespace

TEST_CASE("mixer plays a mono clip on both channels") {
    Mixer mixer;
    mixer.set_output(44100, 2);
    mixer.play(make_clip(44100, 1, {1000, 1000, 1000}), 1.0f);
    auto out = run(mixer, 2);
    CHECK(out[0] == 1000);
    CHECK(out[1] == 1000);
    CHECK(out[2] == 1000);
    CHECK(out[3] == 1000);
    auto rest = run(mixer, 4);
    CHECK(rest[0] == 1000); // кадр 3
    CHECK(rest[2] == 0);    // клип закончился
}

TEST_CASE("mixer sums voices and applies gain") {
    Mixer mixer;
    mixer.set_output(44100, 2);
    mixer.play(make_clip(44100, 1, {1000}), 1.0f);
    mixer.play(make_clip(44100, 1, {2000}), 1.0f);
    auto out = run(mixer, 1);
    CHECK(out[0] == 3000);

    Mixer g;
    g.set_output(44100, 2);
    g.play(make_clip(44100, 1, {1000}), 0.5f);
    auto go = run(g, 1);
    CHECK(go[0] == 500);
}

TEST_CASE("mixer clamps and applies master volume") {
    Mixer mixer;
    mixer.set_output(44100, 2);
    mixer.set_master_volume(0.5f);
    mixer.play(make_clip(44100, 1, {30000}), 1.0f);
    auto out = run(mixer, 1);
    CHECK(out[0] == 15000);

    Mixer loud;
    loud.set_output(44100, 2);
    loud.play(make_clip(44100, 1, {30000}), 1.0f);
    loud.play(make_clip(44100, 1, {30000}), 1.0f);
    auto lo = run(loud, 1);
    CHECK(lo[0] == 32767);
}

TEST_CASE("mixer resamples by stepping the source cursor") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    mixer.play(make_clip(44100, 1, {100, 200, 300, 400, 500}), 1.0f);
    auto out = run(mixer, 2);
    CHECK(out[0] == 100);   // pos 0
    CHECK(out[2] == 300);   // pos 2.0 после шага 2.0
}

TEST_CASE("mixer downmixes stereo to mono") {
    Mixer mixer;
    mixer.set_output(44100, 1);
    mixer.play(make_clip(44100, 2, {100, 300, 200, 400}), 1.0f);
    std::vector<std::int16_t> out(2, 0);
    mixer.mix(out.data(), 2);
    CHECK(out[0] == 200); // (100+300)/2
    CHECK(out[1] == 300); // (200+400)/2
}

TEST_CASE("mixer caps voices and evicts the oldest") {
    Mixer mixer;
    mixer.set_output(44100, 2);
    for (int i = 0; i < 33; ++i) mixer.play(make_clip(44100, 1, {100}), 1.0f);
    auto out = run(mixer, 1);
    CHECK(out[0] == 3200); // 32 voices * 100, oldest evicted not 3300
}

TEST_CASE("mixer interpolates fractional positions") {
    Mixer mixer;
    mixer.set_output(33075, 2); // step = 44100/33075 = 4/3
    mixer.play(make_clip(44100, 1, {0, 400}), 1.0f);
    auto out = run(mixer, 2);
    CHECK(out[0] == 0);
    CHECK(out[2] > 0);
    CHECK(out[2] < 400);
    CHECK(out[2] == 267); // linear interp at pos 4/3 between 400 and 0
}

TEST_CASE("mixer clamps invalid output channel count to stereo") {
    Mixer mixer;
    mixer.set_output(44100, 3); // invalid -> falls back to 2
    mixer.play(make_clip(44100, 1, {1000}), 1.0f);
    auto out = run(mixer, 1);
    CHECK(out[0] == 1000);
    CHECK(out[1] == 1000);
}

TEST_CASE("mixer loops a sample voice") {
    Mixer mixer;
    mixer.set_output(44100, 2);
    mixer.play(make_clip(44100, 1, {100, 200}), 1.0f, true);
    auto out = run(mixer, 6);
    CHECK(out[0] == 100);
    CHECK(out[2] == 200);
    CHECK(out[4] == 100);
    CHECK(out[6] == 200);
    CHECK(out[8] == 100);
    CHECK(out[10] == 200);
}

TEST_CASE("mixer fade to zero deactivates") {
    Mixer mixer;
    mixer.set_output(44100, 2);
    auto handle = mixer.play(make_clip(44100, 1, std::vector<std::int16_t>(4096, 1000)), 1.0f);
    mixer.set_gain(handle, 0.0f, 10);
    auto out = run(mixer, 2000);
    CHECK(out[0] == 1000);
    CHECK(out[2 * 100] < 1000);
    CHECK(out[2 * 100] > 0);
    CHECK(out[2 * 500] == 0);
    CHECK(out[2 * 1999] == 0);
}

TEST_CASE("mixer stop silences a voice") {
    Mixer mixer;
    mixer.set_output(44100, 2);
    auto handle = mixer.play(make_clip(44100, 1, std::vector<std::int16_t>(64, 1000)), 1.0f);
    mixer.stop(handle);
    auto out = run(mixer, 2);
    CHECK(out[0] == 0);
    CHECK(out[2] == 0);
}

TEST_CASE("mixer stream voice pulls frames") {
    Mixer mixer;
    mixer.set_output(44100, 2);
    auto life = std::make_shared<StreamLife>();
    mixer.play_stream(std::make_shared<FakeStream>(life), 1.0f);
    auto out = run(mixer, 2);
    CHECK(out[0] == 1000);
    CHECK(out[1] == 1000);
    CHECK(out[2] == 1000);
    CHECK(out[3] == 1000);
}

TEST_CASE("mixer retired stream is destroyed on main thread") {
    Mixer mixer;
    mixer.set_output(44100, 2);
    auto life = std::make_shared<StreamLife>();
    auto stream = std::make_shared<FakeStream>(life);
    auto handle = mixer.play_stream(stream, 1.0f);
    stream.reset();
    mixer.stop(handle);
    run(mixer, 1);
    CHECK(life->stopped);
    CHECK_FALSE(life->destroyed);
    mixer.collect();
    CHECK(life->destroyed);
    CHECK(life->dtor_thread == std::this_thread::get_id());
}

TEST_CASE("mixer rounds once at output") {
    Mixer mixer;
    mixer.set_output(44100, 2);
    mixer.set_master_volume(0.5f);
    mixer.play(make_clip(44100, 1, {1}), 0.5f);
    auto out = run(mixer, 1);
    CHECK(out[0] == 0); // round(1 * 0.5 * 0.5) == 0
    CHECK(out[1] == 0);
}

TEST_CASE("mixer downmixes stream to mono") {
    Mixer mixer;
    mixer.set_output(44100, 1);
    auto life = std::make_shared<StreamLife>();
    mixer.play_stream(std::make_shared<FakeStream>(life, 1000, 3000), 1.0f);
    std::vector<std::int16_t> out(4, 0);
    mixer.mix(out.data(), 4);
    CHECK(out[0] == 2000); // (1000 + 3000) / 2
    CHECK(out[1] == 2000);
}

TEST_CASE("mixer fade in from silent") {
    Mixer mixer;
    mixer.set_output(44100, 2);
    auto handle = mixer.play(make_clip(44100, 1, std::vector<std::int16_t>(4096, 1000)), 0.0f);
    mixer.set_gain(handle, 1.0f, 10);
    auto out = run(mixer, 2000);
    CHECK(out[0] == 0);
    CHECK(out[2 * 100] > 0);
    CHECK(out[2 * 100] < 1000);
    CHECK(out[2 * 500] == 1000);
}

TEST_CASE("mixer evicts a stream voice when full") {
    Mixer mixer;
    mixer.set_output(44100, 2);
    auto life = std::make_shared<StreamLife>();
    mixer.play_stream(std::make_shared<FakeStream>(life), 1.0f);
    for (int i = 0; i < 32; ++i) mixer.play(make_clip(44100, 1, {100}), 1.0f);
    auto out = run(mixer, 1);
    CHECK(out[0] == 3200);
    CHECK(life->stopped);
    CHECK_FALSE(life->destroyed);
    mixer.collect();
    CHECK(life->destroyed);
}

TEST_CASE("mixer parks a stream when the retired ring is full and retries") {
    Mixer mixer;
    mixer.set_output(44100, 2);
    auto fill_life = std::make_shared<StreamLife>();
    for (int i = 0; i < 255; ++i) {
        auto handle = mixer.play_stream(std::make_shared<FakeStream>(fill_life), 1.0f);
        run(mixer, 1);
        mixer.stop(handle);
        run(mixer, 1);
    }

    auto life = std::make_shared<StreamLife>();
    auto handle = mixer.play_stream(std::make_shared<FakeStream>(life), 1.0f);
    run(mixer, 1);
    mixer.stop(handle);
    run(mixer, 1);
    CHECK(life->stopped);
    CHECK_FALSE(life->destroyed);

    mixer.collect();
    CHECK_FALSE(life->destroyed); // still parked in the inactive voice

    run(mixer, 1); // retry moves the parked stream into the freed ring
    CHECK_FALSE(life->destroyed);
    mixer.collect();
    CHECK(life->destroyed);
}

TEST_CASE("mixer retains a start command when no voice can be evicted") {
    Mixer mixer;
    mixer.set_output(44100, 2);
    auto fill_life = std::make_shared<StreamLife>();
    for (int i = 0; i < 255; ++i) {
        auto handle = mixer.play_stream(std::make_shared<FakeStream>(fill_life), 1.0f);
        run(mixer, 1);
        mixer.stop(handle);
        run(mixer, 1);
    }

    auto parked_life = std::make_shared<StreamLife>();
    std::vector<Mixer::VoiceHandle> parked;
    for (int i = 0; i < 32; ++i) {
        parked.push_back(mixer.play_stream(std::make_shared<FakeStream>(parked_life), 1.0f));
        run(mixer, 1);
    }
    for (auto handle : parked) mixer.stop(handle);
    run(mixer, 1); // ring full -> all 32 streams are parked in inactive voices

    auto life = std::make_shared<StreamLife>();
    mixer.play_stream(std::make_shared<FakeStream>(life), 1.0f);
    run(mixer, 1); // no evictable slot -> start command fails and keeps ownership
    CHECK_FALSE(life->destroyed);

    mixer.collect();
    run(mixer, 1); // parked streams retire, then the retained start applies
    CHECK_FALSE(life->destroyed);
    mixer.collect();
    CHECK_FALSE(life->destroyed); // the now-active voice owns the stream
}

TEST_CASE("mixer positional voice inside radius is audible") {
    Mixer mixer;
    mixer.set_output(44100, 2);
    mixer.set_listener(0.0f, 0.0f);
    auto life = std::make_shared<StreamLife>();
    mixer.play_positional_stream(std::make_shared<FakeStream>(life), 0.0f, 0.0f, 5.0f, 100.0f);
    auto out = run(mixer, 1);
    CHECK(out[0] == out[1]);
    CHECK(out[0] > 0);
    CHECK(out[0] < 1000);
    const float amplitude = static_cast<float>(out[0]) + static_cast<float>(out[1]);
    CHECK(amplitude == doctest::Approx(1000.0f).epsilon(0.01));
}

TEST_CASE("mixer positional voice outside radius is silent") {
    Mixer mixer;
    mixer.set_output(44100, 2);
    mixer.set_listener(0.0f, 0.0f);
    auto life = std::make_shared<StreamLife>();
    mixer.play_positional_stream(std::make_shared<FakeStream>(life), 200.0f, 0.0f, 5.0f, 100.0f);
    auto out = run(mixer, 4);
    for (std::int16_t sample : out) CHECK(sample == 0);
}

TEST_CASE("mixer positional voice pans right") {
    Mixer mixer;
    mixer.set_output(44100, 2);
    mixer.set_listener(0.0f, 0.0f);
    auto life = std::make_shared<StreamLife>();
    mixer.play_positional_stream(std::make_shared<FakeStream>(life), 50.0f, 0.0f, 5.0f, 100.0f);
    auto out = run(mixer, 1);
    CHECK(out[1] > out[0]);
}

TEST_CASE("mixer positional voice fades with distance") {
    Mixer mixer;
    mixer.set_output(44100, 2);
    mixer.set_listener(0.0f, 0.0f);
    auto life = std::make_shared<StreamLife>();
    mixer.play_positional_stream(std::make_shared<FakeStream>(life), 0.0f, -50.0f, 5.0f,
                                 100.0f);
    auto out = run(mixer, 1);
    CHECK(out[0] > 0);
    CHECK(out[0] < 1000);
    CHECK(out[1] > 0);
    CHECK(out[1] < 1000);
}

TEST_CASE("mixer set_mute silences and restores the same stream voice") {
    Mixer mixer;
    mixer.set_output(44100, 2);
    auto life = std::make_shared<StreamLife>();
    auto stream = std::make_shared<FakeStream>(life);
    auto handle = mixer.play_stream(stream, 1.0f);
    auto audible = run(mixer, 2);
    CHECK(audible[0] == 1000);

    mixer.set_mute(handle, true);
    auto muted = run(mixer, 2);
    for (std::int16_t sample : muted) CHECK(sample == 0);

    mixer.set_mute(handle, false);
    auto restored = run(mixer, 2);
    CHECK(restored[0] == 1000);
    CHECK_FALSE(life->stopped);
}

TEST_CASE("mixer set_mute silences and restores a positional voice") {
    Mixer mixer;
    mixer.set_output(44100, 2);
    mixer.set_listener(0.0f, 0.0f);
    auto life = std::make_shared<StreamLife>();
    auto stream = std::make_shared<FakeStream>(life);
    auto handle = mixer.play_positional_stream(stream, 0.0f, 0.0f, 5.0f, 100.0f);
    auto audible = run(mixer, 1);
    CHECK(audible[0] > 0);

    mixer.set_mute(handle, true);
    auto muted = run(mixer, 4);
    for (std::int16_t sample : muted) CHECK(sample == 0);

    mixer.set_mute(handle, false);
    auto restored = run(mixer, 1);
    CHECK(restored[0] > 0);
    CHECK_FALSE(life->stopped);
}

TEST_CASE("mixer positional attenuation is inverse distance") {
    const float distances[] = {5.0f, 10.0f, 20.0f, 100.0f};
    const float expected[] = {1000.0f, 500.0f, 250.0f, 50.0f};
    for (int i = 0; i < 4; ++i) {
        Mixer mixer;
        mixer.set_output(44100, 2);
        mixer.set_listener(0.0f, 0.0f, 0.0f);
        auto life = std::make_shared<StreamLife>();
        mixer.play_positional_stream(std::make_shared<FakeStream>(life), 0.0f, distances[i],
                                     5.0f, 100.0f);
        auto out = run(mixer, 1);
        const float amplitude = static_cast<float>(out[0]) + static_cast<float>(out[1]);
        CHECK(amplitude == doctest::Approx(expected[i]).epsilon(0.02));
    }
}

TEST_CASE("mixer positional attenuation uses the listener rolloff factor") {
    Mixer mixer;
    mixer.set_output(44100, 2);
    Mixer::Listener listener;
    listener.rolloff = 2.0f;
    mixer.set_listener(listener);
    auto life = std::make_shared<StreamLife>();
    mixer.play_positional_stream(std::make_shared<FakeStream>(life), 0.0f, 10.0f, 5.0f,
                                 100.0f);
    auto out = run(mixer, 1);
    const float amplitude = static_cast<float>(out[0]) + static_cast<float>(out[1]);
    CHECK(amplitude == doctest::Approx(1000.0f / 3.0f).epsilon(0.02));
}

TEST_CASE("mixer positional attenuation disables rolloff when factor is not positive") {
    for (float rolloff : {0.0f, -1.0f}) {
        Mixer mixer;
        mixer.set_output(44100, 2);
        Mixer::Listener listener;
        listener.rolloff = rolloff;
        mixer.set_listener(listener);
        auto life = std::make_shared<StreamLife>();
        mixer.play_positional_stream(std::make_shared<FakeStream>(life), 0.0f, 10.0f,
                                     5.0f, 100.0f);
        auto out = run(mixer, 1);
        const float amplitude =
            static_cast<float>(out[0]) + static_cast<float>(out[1]);
        CHECK(amplitude == doctest::Approx(1000.0f).epsilon(0.02));
    }
}

TEST_CASE("mixer positional gain includes listener z") {
    Mixer mixer;
    mixer.set_output(44100, 2);
    mixer.set_listener(0.0f, 0.0f, 4.0f);
    auto life = std::make_shared<StreamLife>();
    mixer.play_positional_stream(std::make_shared<FakeStream>(life), 0.0f, 0.0f, 1.0f, 100.0f);
    auto out = run(mixer, 1);
    const float amplitude = static_cast<float>(out[0]) + static_cast<float>(out[1]);
    CHECK(amplitude == doctest::Approx(250.0f).epsilon(0.02));
}

TEST_CASE("mixer positional gate includes the outer boundary") {
    Mixer mixer;
    mixer.set_output(44100, 2);
    mixer.set_listener(0.0f, 0.0f, 0.0f);
    auto life = std::make_shared<StreamLife>();
    mixer.play_positional_stream(std::make_shared<FakeStream>(life), 0.0f, 100.0f, 5.0f,
                                 100.0f);
    auto out = run(mixer, 1);
    const float amplitude = static_cast<float>(out[0]) + static_cast<float>(out[1]);
    CHECK(amplitude == doctest::Approx(50.0f).epsilon(0.02));
}

TEST_CASE("mixer reports whether a voice is active") {
    Mixer mixer;
    mixer.set_output(44100, 2);
    CHECK_FALSE(mixer.is_active(0));

    auto handle = mixer.play(make_clip(44100, 1, {1000, 1000}), 1.0f);
    CHECK_FALSE(mixer.is_active(handle));

    run(mixer, 1);
    CHECK(mixer.is_active(handle));

    mixer.stop(handle);
    run(mixer, 1);
    CHECK_FALSE(mixer.is_active(handle));
}

TEST_CASE("mixer positional pan uses the isometric listener orientation") {
    struct PanCase {
        float x, y;
        float left, right;
    };
    const PanCase cases[] = {
        {5.0f, 0.0f, 0.0f, 1000.0f},
        {-5.0f, 0.0f, 1000.0f, 0.0f},
        {0.0f, -5.0f, 500.0f, 500.0f},
        {0.0f, 5.0f, 500.0f, 500.0f},
    };
    for (const PanCase& c : cases) {
        Mixer mixer;
        mixer.set_output(44100, 2);
        mixer.set_listener(0.0f, 0.0f, 0.0f);
        auto life = std::make_shared<StreamLife>();
        mixer.play_positional_stream(std::make_shared<FakeStream>(life), c.x, c.y, 5.0f,
                                     100.0f);
        auto out = run(mixer, 1);
        CHECK(out[0] == doctest::Approx(c.left).epsilon(0.01));
        CHECK(out[1] == doctest::Approx(c.right).epsilon(0.01));
    }
}

TEST_CASE("mixer positional pan uses the Microsoft tangent law diagonally") {
    {
        Mixer mixer;
        mixer.set_output(44100, 2);
        mixer.set_listener(0.0f, 0.0f, 0.0f);
        auto life = std::make_shared<StreamLife>();
        mixer.play_positional_stream(std::make_shared<FakeStream>(life), 5.0f, -5.0f, 5.0f,
                                     100.0f);
        auto out = run(mixer, 1);
        CHECK(out[0] == doctest::Approx(207.1f).epsilon(0.02));
        CHECK(out[1] == doctest::Approx(500.0f).epsilon(0.02));
    }
    {
        Mixer mixer;
        mixer.set_output(44100, 2);
        mixer.set_listener(0.0f, 0.0f, 0.0f);
        auto life = std::make_shared<StreamLife>();
        mixer.play_positional_stream(std::make_shared<FakeStream>(life), -5.0f, -5.0f, 5.0f,
                                     100.0f);
        auto out = run(mixer, 1);
        CHECK(out[0] == doctest::Approx(500.0f).epsilon(0.02));
        CHECK(out[1] == doctest::Approx(207.1f).epsilon(0.02));
    }
}

TEST_CASE("mixer positional fallback uses min distance 1 when inner is zero") {
    Mixer mixer;
    mixer.set_output(44100, 2);
    mixer.set_listener(0.0f, 0.0f, 0.0f);
    auto life = std::make_shared<StreamLife>();
    mixer.play_positional_stream(std::make_shared<FakeStream>(life), 0.0f, 2.0f, 0.0f,
                                 100.0f);
    auto out = run(mixer, 1);
    const float amplitude = static_cast<float>(out[0]) + static_cast<float>(out[1]);
    CHECK(amplitude == doctest::Approx(500.0f).epsilon(0.02));
}

TEST_CASE("mixer near-field front voice keeps symmetry") {
    Mixer mixer;
    mixer.set_output(44100, 2);
    mixer.set_listener(0.0f, 0.0f, 0.0f);
    auto life = std::make_shared<StreamLife>();
    mixer.play_positional_stream(std::make_shared<FakeStream>(life), 0.0f, -1.0f, 5.0f,
                                 100.0f);
    auto out = run(mixer, 1);
    CHECK(out[0] == doctest::Approx(500.0f).epsilon(0.01));
    CHECK(out[1] == doctest::Approx(500.0f).epsilon(0.01));
}

TEST_CASE("mixer positional pan blends to the opposite side in the near field") {
    Mixer mixer;
    mixer.set_output(44100, 2);
    mixer.set_listener(0.0f, 0.0f, 0.0f);
    auto life = std::make_shared<StreamLife>();
    mixer.play_positional_stream(std::make_shared<FakeStream>(life), 1.0f, 0.0f, 5.0f,
                                 100.0f);
    auto out = run(mixer, 1);
    CHECK(out[0] == doctest::Approx(300.0f).epsilon(0.02));
    CHECK(out[1] == doctest::Approx(700.0f).epsilon(0.02));
}

TEST_CASE("mixer mode 2 listener uses top-down distance and pan") {
    struct Case {
        float sx, sy, sz;
        float gain;
        bool pan_right;
    };
    const Case cases[] = {
        {0.0f, 0.0f, 0.0f, 136.67f, false},
        {5.0f, 0.0f, 0.0f, 134.81f, true},
        {0.0f, 5.0f, 0.0f, 134.81f, false},
    };
    for (const Case& c : cases) {
        Mixer mixer;
        mixer.set_output(44100, 2);
        Mixer::Listener listener;
        listener.x = 0.0f;
        listener.y = 0.0f;
        listener.z = 30.0f;
        listener.front_x = 0.0f;
        listener.front_y = 0.0f;
        listener.front_z = -1.0f;
        listener.top_x = 0.0f;
        listener.top_y = -1.0f;
        listener.top_z = 0.0f;
        mixer.set_listener(listener);
        auto life = std::make_shared<StreamLife>();
        mixer.play_positional_stream(std::make_shared<FakeStream>(life), c.sx, c.sy, 4.1f,
                                     100.0f, 1.0f, c.sz);
        auto out = run(mixer, 1);
        const float sum = static_cast<float>(out[0]) + static_cast<float>(out[1]);
        CHECK(sum == doctest::Approx(c.gain).epsilon(0.02));
        if (c.pan_right) CHECK(out[1] > out[0]);
        else CHECK(out[1] == doctest::Approx(out[0]).epsilon(0.02));
    }
}

TEST_CASE("mixer mode 2 near-field uses x/z radius") {
    Mixer mixer;
    mixer.set_output(44100, 2);
    Mixer::Listener listener;
    listener.z = 30.0f;
    listener.front_z = -1.0f;
    listener.front_y = 0.0f;
    listener.top_y = -1.0f;
    listener.top_z = 0.0f;
    mixer.set_listener(listener);
    auto life = std::make_shared<StreamLife>();
    mixer.play_positional_stream(std::make_shared<FakeStream>(life), 0.0f, 0.0f, 4.1f,
                                 100.0f, 1.0f, 29.0f);
    auto out = run(mixer, 1);
    CHECK(out[0] == doctest::Approx(500.0f).epsilon(0.02));
    CHECK(out[1] == doctest::Approx(500.0f).epsilon(0.02));
}
