#include <doctest/doctest.h>
#include "gl/audio/ambience.hpp"
#include "gl/assets/bytes.hpp"
#include "gl/assets/lvl.hpp"
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

using namespace gl::audio;
using gl::assets::Bytes;
using gl::assets::LvlEnvSound;

namespace {
class FakeStream : public StreamSource {
  public:
    int pull(std::int16_t* out, int frames) override {
        pulled += frames;
        for (int f = 0; f < frames; ++f) {
            out[f * 2] = 1000;
            out[f * 2 + 1] = 1000;
        }
        return frames;
    }
    bool finished() const override { return false; }
    void request_stop() override { stop_called = true; }

    int pulled = 0;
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
        if (p == "sounds/locations/mech.wav") return Bytes(p.begin(), p.end());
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

LvlEnvSound make_sound(std::string path, float x, float y, float field6, float vol,
                       float field7, std::uint32_t flags) {
    LvlEnvSound sound;
    sound.path = std::move(path);
    sound.x = x;
    sound.y = y;
    sound.field6 = field6;
    sound.vol_a = vol;
    sound.field7 = field7;
    sound.c = flags;
    return sound;
}

std::vector<std::int16_t> run(Mixer& mixer, int frames) {
    std::vector<std::int16_t> out(static_cast<std::size_t>(frames) * 2, 0);
    mixer.mix(out.data(), frames);
    return out;
}

bool any_audible(const std::vector<std::int16_t>& out) {
    for (std::int16_t sample : out)
        if (sample != 0) return true;
    return false;
}
} // namespace

TEST_CASE("ambience applies only resolvable positional records") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log));

    std::vector<LvlEnvSound> sounds;
    sounds.push_back(make_sound("sounds/locations/mech.wav", 0, 0, 5, 1.0f, 100, 0));
    sounds.push_back(make_sound("sounds/locations/bulk.wav", 0, 0, 5, 1.0f, 100, 0));
    sounds.push_back(make_sound("sounds/locations/mech.wav", 0, 0, 5, 1.0f, 0, 0));
    sounds.push_back(make_sound("", 0, 0, 5, 1.0f, 100, 0));

    ambience.apply(sounds);

    REQUIRE(log.size() == 1);
    CHECK(log[0].path == "sounds/locations/mech.wav");
    CHECK(log[0].format == StreamFormat::wav);
    CHECK(log[0].loop);
    CHECK(log[0].rate == mixer.output_rate());
}

TEST_CASE("ambience starts a positional voice and stays audible inside range") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log));

    ambience.apply({make_sound("sounds/locations/mech.wav", 0, 0, 5, 1.0f, 100, 0)});
    REQUIRE(log.size() == 1);

    ambience.update(0.0f, 0.0f, true);
    auto out = run(mixer, 8);

    CHECK(log[0].stream->pulled > 0);
    CHECK(any_audible(out));
}

TEST_CASE("ambience uses field6 not field3 as inner attenuation distance") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log));

    LvlEnvSound sound = make_sound("sounds/locations/mech.wav", 0, 75, 50, 1.0f, 100, 0);
    sound.radius = 1.0f;
    ambience.apply({sound});
    REQUIRE(log.size() == 1);

    ambience.update(0.0f, 0.0f, true);
    auto out = run(mixer, 8);

    const float mag = std::sqrt(static_cast<float>(out[0]) * out[0] +
                                static_cast<float>(out[1]) * out[1]);
    CHECK(std::fabs(mag - 500.0f) <= 20.0f);
}

TEST_CASE("ambience positional voice is silent outside range") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log));

    ambience.apply({make_sound("sounds/locations/mech.wav", 0, 0, 5, 1.0f, 100, 0)});
    REQUIRE(log.size() == 1);

    ambience.update(500.0f, 500.0f, true);
    auto out = run(mixer, 8);

    for (std::int16_t sample : out) CHECK(sample == 0);
}

TEST_CASE("ambience gates day-only emitters by phase") {
    {
        Mixer mixer;
        mixer.set_output(22050, 2);
        std::vector<OpenRecord> log;
        Ambience ambience(mixer, make_loader(), make_factory(log));
        ambience.apply({make_sound("sounds/locations/mech.wav", 0, 0, 5, 1.0f, 100, 0x2)});
        ambience.update(0.0f, 0.0f, true);
        CHECK(any_audible(run(mixer, 8)));
    }
    {
        Mixer mixer;
        mixer.set_output(22050, 2);
        std::vector<OpenRecord> log;
        Ambience ambience(mixer, make_loader(), make_factory(log));
        ambience.apply({make_sound("sounds/locations/mech.wav", 0, 0, 5, 1.0f, 100, 0x2)});
        ambience.update(0.0f, 0.0f, false);
        auto out = run(mixer, 8);
        for (std::int16_t sample : out) CHECK(sample == 0);
    }
}

TEST_CASE("ambience gates night-only emitters by phase") {
    {
        Mixer mixer;
        mixer.set_output(22050, 2);
        std::vector<OpenRecord> log;
        Ambience ambience(mixer, make_loader(), make_factory(log));
        ambience.apply({make_sound("sounds/locations/mech.wav", 0, 0, 5, 1.0f, 100, 0x1)});
        ambience.update(0.0f, 0.0f, false);
        CHECK(any_audible(run(mixer, 8)));
    }
    {
        Mixer mixer;
        mixer.set_output(22050, 2);
        std::vector<OpenRecord> log;
        Ambience ambience(mixer, make_loader(), make_factory(log));
        ambience.apply({make_sound("sounds/locations/mech.wav", 0, 0, 5, 1.0f, 100, 0x1)});
        ambience.update(0.0f, 0.0f, true);
        auto out = run(mixer, 8);
        for (std::int16_t sample : out) CHECK(sample == 0);
    }
}

TEST_CASE("ambience stop requests stop on streams") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log));
    ambience.apply({make_sound("sounds/locations/mech.wav", 0, 0, 5, 1.0f, 100, 0)});
    REQUIRE(log.size() == 1);

    ambience.update(0.0f, 0.0f, true);
    run(mixer, 4);
    ambience.stop();
    run(mixer, 4);
    mixer.collect();

    CHECK(log[0].stream->stop_called);
}

TEST_CASE("ambience night-only emitter revives at night without reapplying") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log));
    ambience.apply({make_sound("sounds/locations/mech.wav", 0, 0, 5, 1.0f, 100, 0x1)});
    REQUIRE(log.size() == 1);

    ambience.update(0.0f, 0.0f, true);
    auto day = run(mixer, 8);
    for (std::int16_t sample : day) CHECK(sample == 0);
    REQUIRE(log.size() == 1);

    ambience.update(0.0f, 0.0f, false);
    auto night = run(mixer, 8);
    CHECK(any_audible(night));
    CHECK(log.size() == 1);
}

TEST_CASE("ambience applies vol_a once as effective gain") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log));
    ambience.apply({make_sound("sounds/locations/mech.wav", 0, 0, 5, 0.5f, 100, 0)});
    REQUIRE(log.size() == 1);

    ambience.update(0.0f, 0.0f, true);
    auto out = run(mixer, 1);
    const float mag = std::sqrt(static_cast<float>(out[0]) * out[0] +
                                static_cast<float>(out[1]) * out[1]);
    CHECK(mag == doctest::Approx(500.0f).epsilon(0.01));
}

TEST_CASE("ambience treats zero vol_a as full volume") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log));
    ambience.apply({make_sound("sounds/locations/mech.wav", 0, 0, 5, 0.0f, 100, 0)});
    REQUIRE(log.size() == 1);

    ambience.update(0.0f, 0.0f, true);
    auto out = run(mixer, 1);
    const float mag = std::sqrt(static_cast<float>(out[0]) * out[0] +
                                static_cast<float>(out[1]) * out[1]);
    CHECK(mag == doctest::Approx(1000.0f).epsilon(0.01));
}
