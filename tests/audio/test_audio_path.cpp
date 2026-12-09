#include <doctest/doctest.h>
#include "gl/audio/audio_path.hpp"
#include <string>
#include <vector>

using namespace gl::audio;
using gl::assets::Bytes;

namespace {
Bytes tiny() { return Bytes{1, 2, 3}; }
} // namespace

TEST_CASE("resolve_audio_path probes .wav before .ogg") {
    std::vector<std::string> tried;
    FileLoader loader = [&](std::string_view p) -> gl::Result<Bytes> {
        tried.emplace_back(p);
        if (p == "music/gl06.ogg") return tiny();
        return gl::Error{gl::ErrorCode::io, "missing"};
    };
    auto r = resolve_audio_path(loader, "music\\GL06.wav");
    REQUIRE(r.has_value());
    CHECK(r->path == "music/gl06.ogg");
    REQUIRE(!tried.empty());
    CHECK(tried.front() == "music/gl06.wav");
    REQUIRE(tried.size() >= 2);
    CHECK(tried[1] == "music/gl06.ogg");
}

TEST_CASE("resolve_audio_path keeps an existing explicit path") {
    FileLoader loader = [](std::string_view p) -> gl::Result<Bytes> {
        if (p == "sounds/ambience/x/dayloop.wav") return tiny();
        return gl::Error{gl::ErrorCode::io, "missing"};
    };
    auto r = resolve_audio_path(loader, "sounds\\ambience\\x\\dayloop.wav");
    REQUIRE(r.has_value());
    CHECK(r->path == "sounds/ambience/x/dayloop.wav");
    CHECK_FALSE(r->ogg);
}

TEST_CASE("resolve_audio_path misses loudly with nullopt") {
    FileLoader loader = [](std::string_view) -> gl::Result<Bytes> {
        return gl::Error{gl::ErrorCode::io, "missing"};
    };
    CHECK_FALSE(resolve_audio_path(loader, "music\\nope.wav").has_value());
}
