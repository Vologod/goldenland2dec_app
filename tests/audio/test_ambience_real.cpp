#include "gl/assets/lvl.hpp"
#include "gl/assets/vfs.hpp"
#include "gl/audio/ambience.hpp"
#include <cstdlib>
#include <doctest/doctest.h>
#include <memory>
#include <string>
#include <vector>

using namespace gl::audio;

namespace {
bool game_dir_available() { return std::getenv("GL_GAME_DIR") != nullptr; }

class StubStream : public StreamSource {
  public:
    int pull(std::int16_t* out, int frames) override {
        for (int f = 0; f < frames; ++f) {
            out[f * 2] = 1000;
            out[f * 2 + 1] = 1000;
        }
        return frames;
    }
    bool finished() const override { return false; }
    void request_stop() override {}
};

void run_level(const char* dir, const char* virtual_path) {
    auto vfs = gl::assets::GameVfs::mount(dir);
    REQUIRE(vfs.has_value());
    auto data = vfs->read(virtual_path);
    REQUIRE(data.has_value());
    auto lvl = gl::assets::parse_lvl(data.value());
    REQUIRE(lvl.has_value());

    Mixer mixer;
    mixer.set_output(22050, 2);
    std::vector<std::string> opened;
    FileLoader loader = [](std::string_view p) -> gl::Result<gl::assets::Bytes> {
        return gl::assets::Bytes(p.begin(), p.end());
    };
    StreamFactory factory =
        [&opened](std::shared_ptr<const gl::assets::Bytes> bytes, StreamFormat, bool,
                  int) -> std::shared_ptr<StreamSource> {
        opened.emplace_back(bytes->begin(), bytes->end());
        return std::make_shared<StubStream>();
    };
    Ambience ambience(mixer, loader, factory, [] { return 0.0f; });
    ambience.apply(lvl->environment.sounds);
    ambience.update(0.0f, 0.0f, true, 1000);
    ambience.update(0.0f, 0.0f, true, 1001);

    std::size_t group_records = 0;
    std::size_t due_non_group = 0;
    for (const auto& sound : lvl->environment.sounds) {
        if (sound.path.empty() || sound.field7 <= 0.0f) continue;
        if (sound.d != 0) {
            ++group_records;
            continue;
        }
        if ((sound.c & 0x80u) != 0 || sound.a == 0) ++due_non_group;
    }
    MESSAGE(virtual_path << ": opened=" << opened.size()
                         << " due_non_group=" << due_non_group
                         << " group_records=" << group_records);
    for (const auto& path : opened) MESSAGE("  opened: " << path);
    REQUIRE(group_records > 0);
    CHECK(opened.size() == due_non_group + 1);
}
} // namespace

TEST_CASE("ambience real: group levels play one member per group" *
          doctest::skip(!game_dir_available())) {
    const char* dir = std::getenv("GL_GAME_DIR");
    REQUIRE(dir != nullptr);
    SUBCASE("l12_1") { run_level(dir, "levels/lvl/l12_1.lvl"); }
    SUBCASE("l1_2") { run_level(dir, "levels/lvl/l1_2.lvl"); }
}
