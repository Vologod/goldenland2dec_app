#include <doctest/doctest.h>
#include "gl/audio/mixer.hpp"
#include <cstdint>
#include <memory>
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
