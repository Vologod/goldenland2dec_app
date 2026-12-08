#include "gl/assets/audio_clip.hpp"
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

TEST_CASE("audio real: decode_ogg rejects garbage") {
    const std::uint8_t junk[16] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
    CHECK_FALSE(decode_ogg(std::span<const std::uint8_t>(junk, 16)).has_value());
}
