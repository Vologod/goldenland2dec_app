#include "gl/assets/audio_clip.hpp"
#include "gl/assets/lvl.hpp"
#include "gl/assets/vfs.hpp"
#include <cstdlib>
#include <doctest/doctest.h>
#include <string>

using namespace gl::assets;

namespace {
bool game_dir_available() { return std::getenv("GL_GAME_DIR") != nullptr; }
} // namespace

TEST_CASE("audio real: decodes wav and ogg from archives" *
          doctest::skip(!game_dir_available())) {
    const char* dir = std::getenv("GL_GAME_DIR");
    REQUIRE(dir != nullptr);
    auto vfs = GameVfs::mount(dir);
    REQUIRE(vfs.has_value());

    auto wav_bytes = vfs->read("sounds/sunduk.wav");
    REQUIRE(wav_bytes.has_value());
    auto wav = decode_wav(wav_bytes.value());
    REQUIRE(wav.has_value());
    CHECK(wav->sample_rate == 44100);
    CHECK(wav->channels == 1);
    CHECK(wav->frame_count() > 0);

    auto ogg_bytes = vfs->read("music/gl06.ogg");
    REQUIRE(ogg_bytes.has_value());
    auto ogg = decode_ogg(ogg_bytes.value());
    REQUIRE(ogg.has_value());
    CHECK(ogg->sample_rate > 0);
    CHECK((ogg->channels == 1 || ogg->channels == 2));
    CHECK(ogg->frame_count() > 0);

    auto voice_bytes = vfs->read("sounds/dialogs/gmansut/da.ogg");
    REQUIRE(voice_bytes.has_value());
    auto voice = decode_ogg(voice_bytes.value());
    REQUIRE(voice.has_value());
    CHECK(voice->frame_count() > 0);
}

TEST_CASE("audio real: level environment from BLK_SENV" *
          doctest::skip(!game_dir_available())) {
    const char* dir = std::getenv("GL_GAME_DIR");
    REQUIRE(dir != nullptr);
    auto vfs = GameVfs::mount(dir);
    REQUIRE(vfs.has_value());
    auto data = vfs->read("levels/lvl/l1_1.lvl");
    REQUIRE(data.has_value());
    auto lvl = parse_lvl(data.value());
    REQUIRE(lvl.has_value());
    CHECK(lvl->environment.music == "music\\GL06.wav");
    CHECK(lvl->environment.day_ambient == "sounds\\ambience\\grass, field\\dayloop.wav");
    CHECK(lvl->environment.night_ambient == "sounds\\ambience\\grass, field\\nightloop.wav");
    CHECK(lvl->environment.sounds.size() == 4);
    REQUIRE(!lvl->environment.sounds.empty());
    CHECK(lvl->environment.sounds[0].path == "sounds\\locations\\mech.wav");
    CHECK(lvl->environment.sounds[1].path == "sounds\\locations\\bulk.wav");

    const auto& mech = lvl->environment.sounds[0];
    CHECK(mech.vol_b == doctest::Approx(1.0f).epsilon(0.001));
    CHECK(mech.field6 == doctest::Approx(4.1f).epsilon(0.001));
    CHECK(mech.field7 == doctest::Approx(63.8f).epsilon(0.001));
    CHECK(mech.a == 25);
    CHECK(mech.b == 40);
    CHECK(mech.c == 0x80u);

    const auto& bulk = lvl->environment.sounds[1];
    CHECK(bulk.vol_b == doctest::Approx(0.70f).epsilon(0.001));
    CHECK(bulk.a == 14);
    CHECK(bulk.b == 43);
    CHECK(bulk.c == 0x08u);
}

TEST_CASE("audio real: decode_ogg rejects garbage") {
    const std::uint8_t junk[16] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
    CHECK_FALSE(decode_ogg(std::span<const std::uint8_t>(junk, 16)).has_value());
}

TEST_CASE("audio real: campaign levels ambient groups sweep" *
          doctest::skip(!game_dir_available())) {
    const char* dir = std::getenv("GL_GAME_DIR");
    REQUIRE(dir != nullptr);
    auto vfs = GameVfs::mount(dir);
    REQUIRE(vfs.has_value());

    std::size_t level_count = 0;
    std::size_t levels_with_groups = 0;
    for (const VfsEntry& entry : vfs->list()) {
        if (entry.path.rfind("levels/lvl/", 0) != 0) continue;
        if (entry.path.size() < 4 ||
            entry.path.compare(entry.path.size() - 4, 4, ".lvl") != 0)
            continue;
        auto data = vfs->read(entry.path);
        REQUIRE_MESSAGE(data.has_value(), entry.path);
        auto lvl = parse_lvl(data.value());
        REQUIRE_MESSAGE(lvl.has_value(), entry.path);
        ++level_count;
        for (const LvlEnvSound& sound : lvl->environment.sounds) {
            if (sound.d != 0) {
                MESSAGE(entry.path << " group=" << sound.d);
                ++levels_with_groups;
                break;
            }
        }
    }
    MESSAGE("levels=" << level_count << " with_groups=" << levels_with_groups);
    CHECK(level_count == 175);
    CHECK(levels_with_groups == 2);
}
