#include <doctest/doctest.h>
#include "gl/audio/audio_stream.hpp"
#include "gl/assets/bytes.hpp"
#include <cstdint>
#include <memory>
#include <vector>

using namespace gl::audio;
using gl::assets::Bytes;

namespace {
void put_u16(Bytes& b, std::uint16_t v) {
    b.push_back(static_cast<std::uint8_t>(v & 0xFF));
    b.push_back(static_cast<std::uint8_t>((v >> 8) & 0xFF));
}
void put_u32(Bytes& b, std::uint32_t v) {
    for (int i = 0; i < 4; ++i) b.push_back(static_cast<std::uint8_t>((v >> (8 * i)) & 0xFF));
}
void put_tag(Bytes& b, const char* t) { for (int i = 0; i < 4; ++i) b.push_back(static_cast<std::uint8_t>(t[i])); }
std::shared_ptr<const Bytes> mono_wav(std::vector<std::int16_t> pcm, std::uint32_t rate) {
    Bytes b; put_tag(b, "RIFF"); put_u32(b, static_cast<std::uint32_t>(36 + pcm.size() * 2)); put_tag(b, "WAVE");
    put_tag(b, "fmt "); put_u32(b, 16); put_u16(b, 1); put_u16(b, 1); put_u32(b, rate);
    put_u32(b, rate * 2); put_u16(b, 2); put_u16(b, 16);
    put_tag(b, "data"); put_u32(b, static_cast<std::uint32_t>(pcm.size() * 2));
    for (auto s : pcm) put_u16(b, static_cast<std::uint16_t>(s));
    return std::make_shared<const Bytes>(std::move(b));
}
} // namespace

TEST_CASE("audio stream pulls WAV frames at source rate") {
    auto wav = mono_wav({1000, 2000, 3000, 4000}, 44100);
    auto stream = open_stream(wav, StreamFormat::wav, false, 44100);
    REQUIRE(stream != nullptr);
    std::vector<std::int16_t> out(4 * 2, 0);
    int got = 0;
    for (int i = 0; i < 200 && got < 4; ++i) got += stream->pull(out.data(), 4 - got);
    CHECK(got == 4);
    CHECK(out[0] == 1000);   // L
    CHECK(out[1] == 1000);   // R (mono dup)
    CHECK(out[6] == 4000);
    CHECK(stream->finished());
}

TEST_CASE("audio stream loops WAV") {
    auto wav = mono_wav({111, 222, 333}, 8000);
    auto stream = open_stream(wav, StreamFormat::wav, true, 8000);
    REQUIRE(stream != nullptr);
    std::vector<std::int16_t> out(6 * 2, 0);
    int got = 0;
    for (int i = 0; i < 400 && got < 6; ++i) got += stream->pull(out.data() + got * 2, 6 - got);
    CHECK(got == 6);
    CHECK(out[0] == 111);
    CHECK(out[2] == 222);
    CHECK(out[4] == 333);
    CHECK(out[6] == 111); // loop from start
}
