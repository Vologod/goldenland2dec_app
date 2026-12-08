#include <doctest/doctest.h>
#include "gl/audio/sound_bank.hpp"
#include <cstdint>
#include <map>
#include <memory>
#include <string>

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
void put_tag(Bytes& b, const char* t) {
    for (int i = 0; i < 4; ++i) b.push_back(static_cast<std::uint8_t>(t[i]));
}
Bytes one_sample_wav() {
    Bytes b;
    put_tag(b, "RIFF"); put_u32(b, 40); put_tag(b, "WAVE");
    put_tag(b, "fmt "); put_u32(b, 16); put_u16(b, 1); put_u16(b, 1);
    put_u32(b, 44100); put_u32(b, 88200); put_u16(b, 2); put_u16(b, 16);
    put_tag(b, "data"); put_u32(b, 2); put_u16(b, 1111);
    return b;
}
} // namespace

TEST_CASE("sound bank resolves an explicit archive path") {
    auto wav = one_sample_wav();
    auto loader = [&](std::string_view path) -> gl::Result<Bytes> {
        if (path == "sounds/ui/click.wav") return wav;
        return gl::Error{gl::ErrorCode::io, std::string("missing ") + std::string(path)};
    };
    SoundBank bank(loader);
    auto clip = bank.get("sounds/ui/click.wav");
    REQUIRE(clip != nullptr);
    CHECK(clip->samples.size() == 1);
    CHECK(clip->samples[0] == 1111);
}

TEST_CASE("sound bank prefixes dialog paths and tries .wav then .ogg") {
    auto wav = one_sample_wav();
    std::vector<std::string> attempted;
    auto loader = [&](std::string_view path) -> gl::Result<Bytes> {
        attempted.emplace_back(path);
        if (path == "sounds/dialogs/gmansut/da.wav") return wav;
        return gl::Error{gl::ErrorCode::io, "missing"};
    };
    SoundBank bank(loader);
    auto clip = bank.get("Gmansut\\da");
    REQUIRE(clip != nullptr);
    REQUIRE(!attempted.empty());
    CHECK(attempted.front() == "sounds/dialogs/gmansut/da.wav");
    CHECK(bank.get("Gmansut\\da") == clip); // кэш
}

TEST_CASE("sound bank keeps extension when present and caches misses") {
    int calls = 0;
    auto loader = [&](std::string_view) -> gl::Result<Bytes> {
        ++calls;
        return gl::Error{gl::ErrorCode::io, "missing"};
    };
    SoundBank bank(loader);
    CHECK(bank.get("Gmansut\\nope.ogg") == nullptr);
    const int after_first = calls;
    CHECK(bank.get("Gmansut\\nope.ogg") == nullptr);
    CHECK(calls == after_first); // miss закэширован
}
