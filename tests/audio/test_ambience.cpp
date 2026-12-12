#include <doctest/doctest.h>
#include "gl/audio/ambience.hpp"
#include "gl/assets/bytes.hpp"
#include "gl/assets/lvl.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace gl::audio;
using gl::assets::Bytes;
using gl::assets::LvlEnvSound;

namespace {
class FakeStream : public StreamSource {
  public:
    explicit FakeStream(int frames = -1) : remaining_(frames) {}

    int pull(std::int16_t* out, int frames) override {
        if (remaining_ == 0) return 0;
        int count = frames;
        if (remaining_ > 0) count = std::min(frames, remaining_);
        for (int f = 0; f < count; ++f) {
            out[f * 2] = 1000;
            out[f * 2 + 1] = 1000;
        }
        if (remaining_ > 0) remaining_ -= count;
        pulled += count;
        return count;
    }
    bool finished() const override { return remaining_ == 0; }
    void request_stop() override { stop_called = true; }

    int pulled = 0;
    bool stop_called = false;

  private:
    int remaining_ = -1;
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
        if (p == "sounds/locations/mech.wav" || p == "sounds/locations/bulk.wav" ||
            p == "sounds/locations/water.wav")
            return Bytes(p.begin(), p.end());
        return gl::Error{gl::ErrorCode::io, "missing"};
    };
}

StreamFactory make_factory(std::vector<OpenRecord>& log, int frames = -1) {
    return [&log, frames](std::shared_ptr<const Bytes> bytes, StreamFormat format, bool loop,
                          int rate) -> std::shared_ptr<StreamSource> {
        if (!bytes) return nullptr;
        auto stream = std::make_shared<FakeStream>(frames);
        log.push_back(
            OpenRecord{std::string(bytes->begin(), bytes->end()), format, loop, rate, stream});
        return stream;
    };
}

LvlEnvSound make_sound(std::string path, float x, float y, float field6, float vol_b,
                       float field7, std::uint32_t flags, std::uint32_t a = 10,
                       std::uint32_t b = 10, std::uint32_t group = 0) {
    LvlEnvSound sound;
    sound.path = std::move(path);
    sound.x = x;
    sound.y = y;
    sound.field6 = field6;
    sound.vol_b = vol_b;
    sound.field7 = field7;
    sound.c = flags;
    sound.a = a;
    sound.b = b;
    sound.d = group;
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

float amplitude(const std::vector<std::int16_t>& out, std::size_t frame = 0) {
    return static_cast<float>(out[frame * 2]) + static_cast<float>(out[frame * 2 + 1]);
}

RandomFn fixed_random(float value) {
    return [value]() { return value; };
}
} // namespace

TEST_CASE("ambience schedules only resolvable records and opens lazily") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(0.0f));

    std::vector<LvlEnvSound> sounds;
    sounds.push_back(make_sound("sounds/locations/mech.wav", 0, 0, 5, 1.0f, 100, 0x80));
    sounds.push_back(make_sound("sounds/locations/bulk.wav", 0, 0, 5, 1.0f, 0, 0x8, 10, 20));
    sounds.push_back(make_sound("", 0, 0, 5, 1.0f, 100, 0x80));
    sounds.push_back(make_sound("sounds/locations/missing.wav", 0, 0, 5, 1.0f, 100, 0x80));

    ambience.apply(sounds);
    CHECK(log.empty());

    ambience.update(0.0f, 0.0f, true, 1000);
    CHECK(log.empty());

    ambience.update(0.0f, 0.0f, true, 2000);
    REQUIRE(log.size() == 1);
    CHECK(log[0].path == "sounds/locations/mech.wav");
    CHECK(log[0].loop);
    CHECK(log[0].rate == mixer.output_rate());
}

TEST_CASE("ambience uses the random interval span when flag 0x8 is set") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(0.5f));
    ambience.apply(
        {make_sound("sounds/locations/bulk.wav", 0, 0, 5, 0.7f, 100, 0x8, 10, 20)});

    ambience.update(0.0f, 0.0f, true, 1000);
    ambience.update(0.0f, 0.0f, true, 2499);
    CHECK(log.empty());
    ambience.update(0.0f, 0.0f, true, 2500);
    REQUIRE(log.size() == 1);
    CHECK_FALSE(log[0].loop);
}

TEST_CASE("ambience reschedules a one-shot after the clip ends") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log, 2), fixed_random(0.0f));
    ambience.apply(
        {make_sound("sounds/locations/bulk.wav", 0, 0, 5, 0.7f, 100, 0x8, 14, 43)});

    ambience.update(0.0f, 0.0f, true, 1000);
    ambience.update(0.0f, 0.0f, true, 2400);
    REQUIRE(log.size() == 1);

    run(mixer, 1);
    ambience.update(0.0f, 0.0f, true, 2401);
    CHECK(log.size() == 1);
    run(mixer, 1);
    run(mixer, 1);

    ambience.update(0.0f, 0.0f, true, 2402);
    CHECK(log.size() == 1);
    ambience.update(0.0f, 0.0f, true, 3801);
    CHECK(log.size() == 1);
    ambience.update(0.0f, 0.0f, true, 3802);
    CHECK(log.size() == 2);
}

TEST_CASE("ambience keeps a loop emitter running without restarting") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(0.0f));
    ambience.apply(
        {make_sound("sounds/locations/mech.wav", 0, 0, 5, 1.0f, 100, 0x80)});

    ambience.update(0.0f, 0.0f, true, 1000);
    ambience.update(0.0f, 0.0f, true, 2000);
    REQUIRE(log.size() == 1);
    CHECK(log[0].loop);
    run(mixer, 1);

    ambience.update(0.0f, 0.0f, true, 2001);
    ambience.update(0.0f, 0.0f, true, 10000);
    CHECK(log.size() == 1);
}

TEST_CASE("ambience uses vol_b as the effective gain") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(0.0f));
    ambience.apply(
        {make_sound("sounds/locations/mech.wav", 0, 0, 5, 0.5f, 100, 0x80)});

    ambience.update(0.0f, 0.0f, true, 1000);
    ambience.update(0.0f, 0.0f, true, 2000);
    auto out = run(mixer, 1);
    CHECK(amplitude(out) == doctest::Approx(500.0f).epsilon(0.01));
}

TEST_CASE("ambience treats zero vol_b as full volume") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(0.0f));
    ambience.apply(
        {make_sound("sounds/locations/mech.wav", 0, 0, 5, 0.0f, 100, 0x80)});

    ambience.update(0.0f, 0.0f, true, 1000);
    ambience.update(0.0f, 0.0f, true, 2000);
    auto out = run(mixer, 1);
    CHECK(amplitude(out) == doctest::Approx(1000.0f).epsilon(0.01));
}

TEST_CASE("ambience ignores vol_a") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(0.0f));
    LvlEnvSound sound = make_sound("sounds/locations/mech.wav", 0, 0, 5, 1.0f, 100, 0x80);
    sound.vol_a = 0.1f;
    ambience.apply({sound});

    ambience.update(0.0f, 0.0f, true, 1000);
    ambience.update(0.0f, 0.0f, true, 2000);
    auto out = run(mixer, 1);
    CHECK(amplitude(out) == doctest::Approx(1000.0f).epsilon(0.01));
}

TEST_CASE("ambience scales positional gain by effect volume") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(0.0f));
    ambience.set_effect_volume(0.5f);
    ambience.apply(
        {make_sound("sounds/locations/mech.wav", 0, 0, 5, 1.0f, 100, 0x80)});

    ambience.update(0.0f, 0.0f, true, 1000);
    ambience.update(0.0f, 0.0f, true, 2000);
    auto out = run(mixer, 1);
    CHECK(amplitude(out) == doctest::Approx(500.0f).epsilon(0.01));
}

TEST_CASE("ambience does not open streams when effect volume is zero") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(0.0f));
    ambience.set_effect_volume(0.0f);
    ambience.apply(
        {make_sound("sounds/locations/mech.wav", 0, 0, 5, 1.0f, 100, 0x80)});

    ambience.update(0.0f, 0.0f, true, 1000);
    ambience.update(0.0f, 0.0f, true, 2000);
    CHECK(log.empty());
}

TEST_CASE("ambience uses field6 as the inner attenuation distance") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(0.0f));
    ambience.apply(
        {make_sound("sounds/locations/mech.wav", 0, 75, 50, 1.0f, 100, 0x80)});

    ambience.update(0.0f, 0.0f, true, 1000);
    ambience.update(0.0f, 0.0f, true, 2000);
    auto out = run(mixer, 1);
    CHECK(amplitude(out) == doctest::Approx(666.7f).epsilon(0.02));
}

TEST_CASE("ambience is silent outside the outer radius") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(0.0f));
    ambience.apply(
        {make_sound("sounds/locations/mech.wav", 0, 0, 5, 1.0f, 100, 0x80)});

    ambience.update(500.0f, 500.0f, true, 1000);
    ambience.update(500.0f, 500.0f, true, 2000);
    auto out = run(mixer, 4);
    for (std::int16_t sample : out) CHECK(sample == 0);
}

TEST_CASE("ambience gate delays a night-only emitter until night") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(0.0f));
    ambience.apply(
        {make_sound("sounds/locations/mech.wav", 0, 0, 5, 1.0f, 100, 0x81)});

    ambience.update(0.0f, 0.0f, true, 1000);
    ambience.update(0.0f, 0.0f, true, 2000);
    CHECK(log.empty());
    ambience.update(0.0f, 0.0f, true, 2001);
    CHECK(log.empty());
    ambience.update(0.0f, 0.0f, true, 3000);
    CHECK(log.empty());
    ambience.update(0.0f, 0.0f, false, 3000);
    CHECK(log.empty());
    ambience.update(0.0f, 0.0f, false, 3001);
    REQUIRE(log.size() == 1);
}

TEST_CASE("ambience mutes an active night-only loop in the day") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(0.0f));
    ambience.apply(
        {make_sound("sounds/locations/mech.wav", 0, 0, 5, 1.0f, 100, 0x81)});

    ambience.update(0.0f, 0.0f, false, 1000);
    ambience.update(0.0f, 0.0f, false, 2000);
    REQUIRE(log.size() == 1);
    CHECK(any_audible(run(mixer, 1)));

    ambience.update(0.0f, 0.0f, true, 3000);
    auto out = run(mixer, 1);
    for (std::int16_t sample : out) CHECK(sample == 0);
}

TEST_CASE("ambience retries a failed stream open after the interval") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    int attempts = 0;
    StreamFactory factory = [&attempts](std::shared_ptr<const Bytes>, StreamFormat, bool,
                                        int) -> std::shared_ptr<StreamSource> {
        ++attempts;
        return nullptr;
    };
    Ambience ambience(mixer, make_loader(), factory, fixed_random(0.0f));
    ambience.apply(
        {make_sound("sounds/locations/bulk.wav", 0, 0, 5, 1.0f, 100, 0x8, 10, 10)});

    ambience.update(0.0f, 0.0f, true, 1000);
    ambience.update(0.0f, 0.0f, true, 2000);
    CHECK(attempts == 1);
    ambience.update(0.0f, 0.0f, true, 2999);
    CHECK(attempts == 1);
    ambience.update(0.0f, 0.0f, true, 3000);
    CHECK(attempts == 2);
}

TEST_CASE("ambience stop requests stop on active streams") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(0.0f));
    ambience.apply(
        {make_sound("sounds/locations/mech.wav", 0, 0, 5, 1.0f, 100, 0x80)});

    ambience.update(0.0f, 0.0f, true, 1000);
    ambience.update(0.0f, 0.0f, true, 2000);
    REQUIRE(log.size() == 1);
    run(mixer, 1);
    ambience.stop();
    run(mixer, 1);
    mixer.collect();
    CHECK(log[0].stream->stop_called);
}

TEST_CASE("ambience holds a pending zero-interval loop start for the grace floor") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(0.0f));
    ambience.apply(
        {make_sound("sounds/locations/mech.wav", 0, 0, 5, 1.0f, 100, 0x80, 0, 0)});

    ambience.update(0.0f, 0.0f, true, 1000);
    ambience.update(0.0f, 0.0f, true, 1000);
    REQUIRE(log.size() == 1);

    ambience.update(0.0f, 0.0f, true, 1001);
    CHECK(log.size() == 1);
    run(mixer, 1);
    CHECK(log.size() == 1);
    CHECK_FALSE(log[0].stream->stop_called);

    ambience.update(0.0f, 0.0f, true, 1002);
    CHECK(log.size() == 1);
}

TEST_CASE("ambience reschedules an emitter whose start never becomes active") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log, 2), fixed_random(0.0f));
    ambience.apply(
        {make_sound("sounds/locations/bulk.wav", 0, 0, 5, 0.7f, 100, 0x8, 10, 20)});

    ambience.update(0.0f, 0.0f, true, 1000);
    ambience.update(0.0f, 0.0f, true, 2000);
    REQUIRE(log.size() == 1);

    run(mixer, 2048);

    ambience.update(0.0f, 0.0f, true, 2001);
    CHECK(log.size() == 1);
    ambience.update(0.0f, 0.0f, true, 3000);
    CHECK(log.size() == 1);
    ambience.update(0.0f, 0.0f, true, 4000);
    REQUIRE(log.size() == 2);
    CHECK(any_audible(run(mixer, 1)));
}

TEST_CASE("ambience combines horizontal offset and source z in attenuation") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(0.0f));
    ambience.apply(
        {make_sound("sounds/locations/mech.wav", 3.0f, 0.0f, 1.0f, 1.0f, 100, 0x80)});
    ambience.update(0.0f, 0.0f, 1.5f, true, 1000);
    ambience.update(0.0f, 0.0f, 1.5f, true, 2000);
    auto out = run(mixer, 1);
    CHECK(amplitude(out) == doctest::Approx(298.14f).epsilon(0.02));
}

TEST_CASE("ambience includes listener and source z in attenuation") {
    {
        Mixer mixer;
        mixer.set_output(22050, 2);
        std::vector<OpenRecord> log;
        Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(0.0f));
        ambience.apply(
            {make_sound("sounds/locations/mech.wav", 0, 0, 1.0f, 1.0f, 100, 0x80)});
        ambience.update(0.0f, 0.0f, 4.0f, true, 1000);
        ambience.update(0.0f, 0.0f, 4.0f, true, 2000);
        auto out = run(mixer, 1);
        CHECK(amplitude(out) == doctest::Approx(250.0f).epsilon(0.02));
    }
    {
        Mixer mixer;
        mixer.set_output(22050, 2);
        std::vector<OpenRecord> log;
        Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(0.0f));
        LvlEnvSound sound = make_sound("sounds/locations/mech.wav", 0, 0, 1.0f, 1.0f, 100, 0x80);
        sound.z = 4.0f;
        ambience.apply({sound});
        ambience.update(0.0f, 0.0f, 0.0f, true, 1000);
        ambience.update(0.0f, 0.0f, 0.0f, true, 2000);
        auto out = run(mixer, 1);
        CHECK(amplitude(out) == doctest::Approx(250.0f).epsilon(0.02));
    }
}

TEST_CASE("ambience accepts an explicit mode 2 listener") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(0.0f));
    ambience.apply(
        {make_sound("sounds/locations/mech.wav", 0, 0, 4.1f, 1.0f, 100, 0x80)});
    Mixer::Listener listener;
    listener.z = 30.0f;
    listener.front_z = -1.0f;
    listener.front_y = 0.0f;
    listener.top_y = -1.0f;
    listener.top_z = 0.0f;
    ambience.update(listener, true, 1000);
    ambience.update(listener, true, 2000);
    auto out = run(mixer, 1);
    CHECK(amplitude(out) == doctest::Approx(136.7f).epsilon(0.02));
}

TEST_CASE("ambience starts a loop without interval delay") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(0.0f));
    ambience.apply(
        {make_sound("sounds/locations/mech.wav", 0, 0, 5, 1.0f, 100, 0x80, 25, 40)});

    ambience.update(0.0f, 0.0f, true, 1000);
    CHECK(log.empty());
    ambience.update(0.0f, 0.0f, true, 1001);
    REQUIRE(log.size() == 1);
    CHECK(log[0].loop);
}

TEST_CASE("ambience starts only one loop from a group") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(0.0f));
    ambience.apply({
        make_sound("sounds/locations/mech.wav", 0, 0, 5, 1.0f, 100, 0x80, 0, 40, 1),
        make_sound("sounds/locations/water.wav", 0, 0, 5, 1.0f, 100, 0x80, 0, 40, 1),
    });

    ambience.update(0.0f, 0.0f, true, 1000);
    ambience.update(0.0f, 0.0f, true, 1001);
    REQUIRE(log.size() == 1);
    CHECK(log[0].path == "sounds/locations/mech.wav");

    ambience.update(0.0f, 0.0f, true, 1002);
    CHECK(log.size() == 1);
}

TEST_CASE("ambience group pick uses the injected random value") {
    for (const auto& [random_value, expected] :
         std::vector<std::pair<float, std::string>>{{0.1f, "sounds/locations/mech.wav"},
                                                    {0.6f, "sounds/locations/water.wav"}}) {
        Mixer mixer;
        mixer.set_output(22050, 2);
        std::vector<OpenRecord> log;
        Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(random_value));
        ambience.apply({
            make_sound("sounds/locations/mech.wav", 0, 0, 5, 1.0f, 100, 0x80, 0, 40, 1),
            make_sound("sounds/locations/water.wav", 0, 0, 5, 1.0f, 100, 0x80, 0, 40, 1),
        });
        ambience.update(0.0f, 0.0f, true, 1000);
        ambience.update(0.0f, 0.0f, true, 1001);
        REQUIRE(log.size() == 1);
        CHECK(log[0].path == expected);
    }
}

TEST_CASE("ambience group pick can skip when the random index is out of range") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(1.0f));
    ambience.apply({
        make_sound("sounds/locations/mech.wav", 0, 0, 5, 1.0f, 100, 0x80, 0, 40, 1),
        make_sound("sounds/locations/water.wav", 0, 0, 5, 1.0f, 100, 0x80, 0, 40, 1),
    });
    ambience.update(0.0f, 0.0f, true, 1000);
    ambience.update(0.0f, 0.0f, true, 1001);
    CHECK(log.empty());
}

TEST_CASE("ambience keeps non-group emitters independent of a group") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(0.0f));
    ambience.apply({
        make_sound("sounds/locations/mech.wav", 0, 0, 5, 1.0f, 100, 0x80, 0, 40, 1),
        make_sound("sounds/locations/bulk.wav", 0, 0, 5, 1.0f, 100, 0x80),
    });
    ambience.update(0.0f, 0.0f, true, 1000);
    ambience.update(0.0f, 0.0f, true, 1001);
    REQUIRE(log.size() == 2);
}

TEST_CASE("ambience day gate blocks a night-only group pick") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(0.0f));
    ambience.apply(
        {make_sound("sounds/locations/mech.wav", 0, 0, 5, 1.0f, 100, 0x81, 0, 40, 1)});
    ambience.update(0.0f, 0.0f, true, 1000);
    ambience.update(0.0f, 0.0f, true, 1001);
    CHECK(log.empty());
}

TEST_CASE("ambience group pick counts only eligible members") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(0.0f));
    ambience.apply({
        make_sound("sounds/locations/mech.wav", 0, 0, 5, 1.0f, 100, 0x81, 0, 40, 1),
        make_sound("sounds/locations/water.wav", 0, 0, 5, 1.0f, 100, 0x80, 0, 40, 1),
    });
    ambience.update(0.0f, 0.0f, true, 1000);
    ambience.update(0.0f, 0.0f, true, 1001);
    REQUIRE(log.size() == 1);
    CHECK(log[0].path == "sounds/locations/water.wav");
}

TEST_CASE("ambience group cutoff postpones an overdue member") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(0.5f));
    ambience.apply(
        {make_sound("sounds/locations/mech.wav", 0, 0, 5, 1.0f, 100, 0x1, 25, 40, 1)});
    ambience.update(0.0f, 0.0f, true, 1000);
    ambience.update(0.0f, 0.0f, true, 1001);
    ambience.update(0.0f, 0.0f, false, 100000);
    CHECK(log.empty());
    ambience.update(0.0f, 0.0f, false, 101249);
    CHECK(log.empty());
    ambience.update(0.0f, 0.0f, false, 101250);
    REQUIRE(log.size() == 1);
}

TEST_CASE("ambience group cutoff truncates the randomized interval") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(0.6667f));
    ambience.apply(
        {make_sound("sounds/locations/mech.wav", 0, 0, 5, 1.0f, 100, 0x1, 25, 40, 1)});
    ambience.update(0.0f, 0.0f, true, 1000);
    ambience.update(0.0f, 0.0f, true, 1001);
    ambience.update(0.0f, 0.0f, false, 100000);
    ambience.update(0.0f, 0.0f, false, 101665);
    CHECK(log.empty());
    ambience.update(0.0f, 0.0f, false, 101666);
    REQUIRE(log.size() == 1);
}

TEST_CASE("ambience group pick distinguishes eligible index from total index") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(0.6f));
    ambience.apply({
        make_sound("sounds/locations/mech.wav", 0, 0, 5, 1.0f, 100, 0x81, 0, 40, 1),
        make_sound("sounds/locations/water.wav", 0, 0, 5, 1.0f, 100, 0x80, 0, 40, 1),
    });
    ambience.update(0.0f, 0.0f, true, 1000);
    ambience.update(0.0f, 0.0f, true, 1001);
    CHECK(log.empty());
}

TEST_CASE("ambience group pick truncates the random index") {
    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<OpenRecord> log;
    Ambience ambience(mixer, make_loader(), make_factory(log), fixed_random(0.5f));
    ambience.apply({
        make_sound("sounds/locations/mech.wav", 0, 0, 5, 1.0f, 100, 0x80, 0, 40, 1),
        make_sound("sounds/locations/bulk.wav", 0, 0, 5, 1.0f, 100, 0x80, 0, 40, 1),
        make_sound("sounds/locations/water.wav", 0, 0, 5, 1.0f, 100, 0x80, 0, 40, 1),
    });
    ambience.update(0.0f, 0.0f, true, 1000);
    ambience.update(0.0f, 0.0f, true, 1001);
    REQUIRE(log.size() == 1);
    CHECK(log[0].path == "sounds/locations/bulk.wav");
}
