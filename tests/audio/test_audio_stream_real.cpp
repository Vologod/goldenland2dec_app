#include "gl/audio/audio_stream.hpp"
#include "gl/assets/vfs.hpp"
#include <chrono>
#include <cstdlib>
#include <doctest/doctest.h>
#include <memory>
#include <thread>
#include <vector>

using namespace gl::audio;

namespace {
bool game_dir_available() { return std::getenv("GL_GAME_DIR") != nullptr; }
}

TEST_CASE("audio stream real: OGG music streams nonzero frames" *
          doctest::skip(!game_dir_available())) {
    const char* dir = std::getenv("GL_GAME_DIR");
    REQUIRE(dir != nullptr);
    auto vfs = gl::assets::GameVfs::mount(dir);
    REQUIRE(vfs.has_value());
    auto bytes = vfs->read("music/gl06.ogg");
    REQUIRE(bytes.has_value());
    auto data = std::make_shared<const gl::assets::Bytes>(std::move(bytes.value()));
    auto stream = open_stream(data, StreamFormat::ogg, true, 44100);
    REQUIRE(stream != nullptr);
    std::vector<std::int16_t> out(1024 * 2, 0);
    int got = 0;
    for (int i = 0; i < 2000 && got == 0; ++i) {
        got = stream->pull(out.data(), 1024);
        if (got == 0) std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    CHECK(got > 0);
    stream->request_stop();
}
