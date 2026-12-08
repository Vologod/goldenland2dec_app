#include <doctest/doctest.h>
#include "gl/assets/audio_clip.hpp"
#include "gl/assets/bytes.hpp"
#include <cstdint>
#include <string>
#include <vector>

using namespace gl::assets;

namespace {
void put_u16(Bytes& b, std::uint16_t v) {
    b.push_back(static_cast<std::uint8_t>(v & 0xFF));
    b.push_back(static_cast<std::uint8_t>((v >> 8) & 0xFF));
}
void put_u32(Bytes& b, std::uint32_t v) {
    for (int i = 0; i < 4; ++i) b.push_back(static_cast<std::uint8_t>((v >> (8 * i)) & 0xFF));
}
void put_tag(Bytes& b, const char* t) {
    for (int i = 0; i < 4; ++i) b.push_back(static_cast<std::uint8_t>(t[i]));
}
Bytes make_wav(std::uint16_t format, std::uint16_t channels, std::uint32_t rate,
               std::uint16_t bits, const Bytes& pcm) {
    Bytes b;
    put_tag(b, "RIFF");
    put_u32(b, static_cast<std::uint32_t>(36 + pcm.size()));
    put_tag(b, "WAVE");
    put_tag(b, "fmt ");
    put_u32(b, 16);
    put_u16(b, format);
    put_u16(b, channels);
    put_u32(b, rate);
    put_u32(b, rate * channels * (bits / 8));
    put_u16(b, static_cast<std::uint16_t>(channels * (bits / 8)));
    put_u16(b, bits);
    put_tag(b, "data");
    put_u32(b, static_cast<std::uint32_t>(pcm.size()));
    b.insert(b.end(), pcm.begin(), pcm.end());
    return b;
}
Bytes make_wav_extensible(std::uint16_t subformat, std::uint16_t channels, std::uint32_t rate,
                          std::uint16_t bits, const Bytes& pcm) {
    Bytes b;
    put_tag(b, "RIFF");
    put_u32(b, static_cast<std::uint32_t>(60 + pcm.size()));
    put_tag(b, "WAVE");
    put_tag(b, "fmt ");
    put_u32(b, 40);
    put_u16(b, 0xFFFE);
    put_u16(b, channels);
    put_u32(b, rate);
    put_u32(b, rate * channels * (bits / 8));
    put_u16(b, static_cast<std::uint16_t>(channels * (bits / 8)));
    put_u16(b, bits);
    put_u16(b, 22);
    put_u16(b, bits);
    put_u32(b, 0);
    put_u16(b, subformat);
    const std::uint8_t guid_tail[14] = {0, 0, 0, 0, 0x10, 0, 0x80, 0, 0, 0xAA, 0, 0x38, 0x9B, 0x71};
    b.insert(b.end(), guid_tail, guid_tail + 14);
    put_tag(b, "data");
    put_u32(b, static_cast<std::uint32_t>(pcm.size()));
    b.insert(b.end(), pcm.begin(), pcm.end());
    return b;
}
} // namespace

TEST_CASE("decode_wav reads PCM16 mono") {
    Bytes pcm;
    put_u16(pcm, 1000);
    put_u16(pcm, static_cast<std::uint16_t>(static_cast<std::int16_t>(-2000)));
    const Bytes wav = make_wav(1, 1, 44100, 16, pcm);
    auto clip = decode_wav(wav);
    REQUIRE(clip.has_value());
    CHECK(clip->channels == 1);
    CHECK(clip->sample_rate == 44100);
    CHECK(clip->frame_count() == 2);
    CHECK(clip->samples[0] == 1000);
    CHECK(clip->samples[1] == -2000);
}

TEST_CASE("decode_wav reads PCM16 stereo") {
    Bytes pcm;
    put_u16(pcm, 100); put_u16(pcm, 200);
    put_u16(pcm, 300); put_u16(pcm, 400);
    const Bytes wav = make_wav(1, 2, 22050, 16, pcm);
    auto clip = decode_wav(wav);
    REQUIRE(clip.has_value());
    CHECK(clip->channels == 2);
    CHECK(clip->sample_rate == 22050);
    CHECK(clip->frame_count() == 2);
    CHECK(clip->samples[3] == 400);
}

TEST_CASE("decode_wav converts unsigned PCM8 to signed") {
    Bytes pcm{128, 129, 127};
    const Bytes wav = make_wav(1, 1, 8000, 8, pcm);
    auto clip = decode_wav(wav);
    REQUIRE(clip.has_value());
    CHECK(clip->samples[0] == 0);
    CHECK(clip->samples[1] == 256);
    CHECK(clip->samples[2] == -256);
}

TEST_CASE("decode_wav rejects non-RIFF and non-PCM") {
    Bytes junk{'N', 'O', 'P', 'E', 0, 0, 0, 0, 'W', 'A', 'V', 'E'};
    CHECK_FALSE(decode_wav(junk).has_value());
    Bytes pcm;
    put_u16(pcm, 1);
    const Bytes adpcm = make_wav(2, 1, 44100, 16, pcm);
    CHECK_FALSE(decode_wav(adpcm).has_value());
}

TEST_CASE("decode_wav reads WAVE_FORMAT_EXTENSIBLE PCM16 mono") {
    Bytes pcm;
    put_u16(pcm, 1234);
    put_u16(pcm, static_cast<std::uint16_t>(static_cast<std::int16_t>(-4321)));
    const Bytes wav = make_wav_extensible(1, 1, 48000, 16, pcm);
    auto clip = decode_wav(wav);
    REQUIRE(clip.has_value());
    CHECK(clip->channels == 1);
    CHECK(clip->sample_rate == 48000);
    CHECK(clip->frame_count() == 2);
    CHECK(clip->samples[0] == 1234);
    CHECK(clip->samples[1] == -4321);
}

TEST_CASE("decode_wav rejects extensible non-PCM subformat") {
    Bytes pcm;
    put_u16(pcm, 10);
    const Bytes wav = make_wav_extensible(3, 1, 48000, 16, pcm);
    auto clip = decode_wav(wav);
    REQUIRE_FALSE(clip.has_value());
    CHECK(clip.error().code == gl::ErrorCode::format);
}
