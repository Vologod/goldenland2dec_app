#include <doctest/doctest.h>
#include "gl/assets/audio_clip.hpp"
#include "gl/audio/soundscape.hpp"
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

using namespace gl::audio;
using gl::assets::Bytes;
using gl::assets::LvlEnvironment;

namespace {
bool ends_with(const std::string& s, std::string_view suffix) {
    return s.size() >= suffix.size() &&
           s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
}

class FakeStream : public StreamSource {
  public:
    int pull(std::int16_t* out, int frames) override {
        for (int f = 0; f < frames; ++f) {
            out[f * 2] = 1000;
            out[f * 2 + 1] = 1000;
        }
        return frames;
    }
    bool finished() const override { return false; }
    void request_stop() override { stop_called = true; }

    bool stop_called = false;
};

struct OpenRecord {
    std::string path;
    StreamFormat format = StreamFormat::wav;
    bool loop = false;
    int rate = 0;
    std::shared_ptr<FakeStream> stream;
};

FileLoader make_loader() {
    return [](std::string_view p) -> gl::Result<Bytes> {
        const std::string s(p);
        if (ends_with(s, ".ogg") || s.rfind("sounds/", 0) == 0) {
            return Bytes(s.begin(), s.end());
        }
        return gl::Error{gl::ErrorCode::io, "missing"};
    };
}

StreamFactory make_factory(std::vector<OpenRecord>& log) {
    return [&log](std::shared_ptr<const Bytes> bytes, StreamFormat format, bool loop,
                  int rate) -> std::shared_ptr<StreamSource> {
        if (!bytes) return nullptr;
        auto stream = std::make_shared<FakeStream>();
        log.push_back(OpenRecord{std::string(bytes->begin(), bytes->end()), format, loop, rate,
                                 stream});
        return stream;
    };
}

std::shared_ptr<const gl::assets::AudioClip> make_clip(std::int16_t value) {
    auto clip = std::make_shared<gl::assets::AudioClip>();
    clip->sample_rate = 22050;
    clip->channels = 1;
    clip->samples.assign(4096, value);
    return clip;
}

ClipProvider make_clips() {
    return [](std::string_view name) -> std::shared_ptr<const gl::assets::AudioClip> {
        if (name == "sounds/ambience/day.wav") return make_clip(1000);
        if (name == "sounds/ambience/night.wav") return make_clip(2000);
        return nullptr;
    };
}

LvlEnvironment make_env() {
    LvlEnvironment env;
    env.music = "music/gl06.wav";
    env.day_ambient = "sounds/ambience/day.wav";
    env.night_ambient = "sounds/ambience/night.wav";
    return env;
}

LvlEnvironment make_music_env() {
    LvlEnvironment env = make_env();
    env.day_ambient.clear();
    env.night_ambient.clear();
    return env;
}

std::vector<std::int16_t> run(Mixer& mixer, int frames) {
    std::vector<std::int16_t> out(static_cast<std::size_t>(frames) * 2, 0);
    mixer.mix(out.data(), frames);
    return out;
}
} // namespace

TEST_CASE("soundscape crossfades day and night clips continuously") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Soundscape soundscape(mixer, make_loader(), make_factory(log), make_clips());
    LvlEnvironment env;
    env.day_ambient = "sounds/ambience/day.wav";
    env.night_ambient = "sounds/ambience/night.wav";
    soundscape.apply(env, 0.25f);
    auto out = run(mixer, 30000);
    const std::int16_t last = out[out.size() - 2];
    CHECK(last == doctest::Approx(1750).epsilon(0.02));

    soundscape.set_day_night(0.75f);
    soundscape.update();
    auto out2 = run(mixer, 30000);
    CHECK(out2[out2.size() - 2] == doctest::Approx(1250).epsilon(0.02));
}

TEST_CASE("soundscape fades day and night in over 1000 ms") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Soundscape soundscape(mixer, make_loader(), make_factory(log), make_clips());
    LvlEnvironment env;
    env.day_ambient = "sounds/ambience/day.wav";
    env.night_ambient = "sounds/ambience/night.wav";
    soundscape.apply(env, 0.5f);

    auto mid = run(mixer, 11025);
    CHECK(mid[mid.size() - 2] == doctest::Approx(750).epsilon(0.02));

    auto full = run(mixer, 13230);
    CHECK(full[full.size() - 2] == doctest::Approx(1500).epsilon(0.02));
}

TEST_CASE("soundscape fades the day clip out over 1000 ms at factor zero") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Soundscape soundscape(mixer, make_loader(), make_factory(log), make_clips());
    LvlEnvironment env;
    env.day_ambient = "sounds/ambience/day.wav";
    env.night_ambient = "sounds/ambience/night.wav";
    soundscape.apply(env, 1.0f);
    run(mixer, 30000);

    soundscape.set_day_night(0.0f);
    soundscape.update();
    auto mid = run(mixer, 11025);
    CHECK(mid[mid.size() - 2] == doctest::Approx(1500).epsilon(0.02));

    auto end = run(mixer, 13230);
    CHECK(end[end.size() - 2] == doctest::Approx(2000).epsilon(0.02));
}

TEST_CASE("soundscape stops the day clip at factor zero and restarts it") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Soundscape soundscape(mixer, make_loader(), make_factory(log), make_clips());
    LvlEnvironment env;
    env.day_ambient = "sounds/ambience/day.wav";
    env.night_ambient = "sounds/ambience/night.wav";
    soundscape.apply(env, 1.0f);
    run(mixer, 30000);
    soundscape.set_day_night(0.0f);
    soundscape.update();
    auto out = run(mixer, 30000);
    CHECK(out[out.size() - 2] == doctest::Approx(2000).epsilon(0.02));
    soundscape.set_day_night(0.5f);
    soundscape.update();
    auto out2 = run(mixer, 30000);
    CHECK(out2[out2.size() - 2] == doctest::Approx(1500).epsilon(0.02));
}

TEST_CASE("soundscape plays only the day clip at factor one") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Soundscape soundscape(mixer, make_loader(), make_factory(log), make_clips());
    LvlEnvironment env;
    env.day_ambient = "sounds/ambience/day.wav";
    env.night_ambient = "sounds/ambience/night.wav";
    soundscape.apply(env, 1.0f);
    auto out = run(mixer, 30000);
    CHECK(out[out.size() - 2] == doctest::Approx(1000).epsilon(0.02));
}

TEST_CASE("soundscape ambient volume scales the day and night clips") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Soundscape soundscape(mixer, make_loader(), make_factory(log), make_clips());
    LvlEnvironment env;
    env.day_ambient = "sounds/ambience/day.wav";
    env.night_ambient = "sounds/ambience/night.wav";
    soundscape.apply(env, 0.5f);
    run(mixer, 30000);

    soundscape.set_ambient_volume(0.5f);
    auto out = run(mixer, 16);
    CHECK(out[out.size() - 2] == doctest::Approx(750).epsilon(0.02));

    soundscape.set_ambient_volume(2.0f);
    auto out2 = run(mixer, 16);
    CHECK(out2[out2.size() - 2] == doctest::Approx(1500).epsilon(0.02));

    soundscape.set_ambient_volume(-1.0f);
    auto out3 = run(mixer, 30000);
    CHECK(out3[out3.size() - 2] == 0);
}

TEST_CASE("soundscape keeps the day clip when the night clip is missing") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Soundscape soundscape(mixer, make_loader(), make_factory(log), make_clips());
    LvlEnvironment env;
    env.day_ambient = "sounds/ambience/day.wav";
    env.night_ambient = "sounds/ambience/missing.wav";
    soundscape.apply(env, 0.5f);
    auto out = run(mixer, 30000);
    CHECK(out[out.size() - 2] == doctest::Approx(500).epsilon(0.02));
}

TEST_CASE("soundscape stop silences the ambient clips") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Soundscape soundscape(mixer, make_loader(), make_factory(log), make_clips());
    LvlEnvironment env;
    env.day_ambient = "sounds/ambience/day.wav";
    env.night_ambient = "sounds/ambience/night.wav";
    soundscape.apply(env, 1.0f);
    run(mixer, 30000);

    soundscape.stop();
    auto out = run(mixer, 4);
    for (auto sample : out) CHECK(sample == 0);
}

TEST_CASE("soundscape apply starts the music stream") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Soundscape soundscape(mixer, make_loader(), make_factory(log), make_clips());
    soundscape.apply(make_music_env(), 1.0f);

    CHECK(soundscape.music_playing());
    REQUIRE(log.size() == 1);
    CHECK(log[0].path == "music/gl06.ogg");
    CHECK(log[0].format == StreamFormat::ogg);
    CHECK(log[0].loop);
    CHECK(log[0].rate == mixer.output_rate());
}

TEST_CASE("soundscape volumes clamp and stop closes the music voice") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Soundscape soundscape(mixer, make_loader(), make_factory(log), make_clips());
    soundscape.apply(make_music_env(), 1.0f);
    REQUIRE(log.size() == 1);
    auto music_stream = log[0].stream;

    soundscape.set_music_volume(0.5f);
    soundscape.set_music_volume(2.0f);
    soundscape.set_ambient_volume(-1.0f);
    CHECK(soundscape.music_playing());

    soundscape.stop();
    CHECK_FALSE(soundscape.music_playing());
    run(mixer, 4);
    mixer.collect();
    CHECK(music_stream->stop_called);
}

TEST_CASE("soundscape applies the music volume to mixed output") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Soundscape soundscape(mixer, make_loader(), make_factory(log), make_clips());

    soundscape.apply(make_music_env(), 1.0f);
    run(mixer, 8);

    soundscape.set_music_volume(0.5f);
    auto quiet = run(mixer, 16);
    for (auto sample : quiet) CHECK(sample == 500);

    soundscape.set_music_volume(2.0f);
    auto loud = run(mixer, 16);
    for (auto sample : loud) CHECK(sample == 1000);
}

TEST_CASE("soundscape apply with empty music warns and skips music") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Soundscape soundscape(mixer, make_loader(), make_factory(log), make_clips());

    LvlEnvironment env = make_env();
    env.music.clear();
    soundscape.apply(env, 1.0f);

    CHECK_FALSE(soundscape.music_playing());
    CHECK(log.empty());
    auto out = run(mixer, 30000);
    CHECK(out[out.size() - 2] == doctest::Approx(1000).epsilon(0.02));
}
