#include <doctest/doctest.h>
#include "gl/audio/mixer.hpp"
#include "gl/audio/stream_source.hpp"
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
    explicit FakeStream(std::shared_ptr<StreamLife> life, std::int16_t value = 1000)
        : life_(std::move(life)), value_(value) {}
    ~FakeStream() override {
        life_->destroyed = true;
        life_->dtor_thread = std::this_thread::get_id();
    }
    int pull(std::int16_t* out, int frames) override {
        for (int f = 0; f < frames; ++f) {
            out[f * 2] = value_;
            out[f * 2 + 1] = value_;
        }
        return frames;
    }
    bool finished() const override { return false; }
    void request_stop() override { life_->stopped = true; }

  private:
    std::shared_ptr<StreamLife> life_;
    std::int16_t value_;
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
