#include "gl/assets/csx.hpp"
#include "gl/assets/vfs.hpp"
#include <cctype>
#include <cstdlib>
#include <doctest/doctest.h>
#include <string>
#include <string_view>

using namespace gl::assets;

namespace {
bool game_dir_available() { return std::getenv("GL_GAME_DIR") != nullptr; }

std::uint32_t u32le(const Bytes& b, std::size_t o) {
    return static_cast<std::uint32_t>(b[o]) |
           (static_cast<std::uint32_t>(b[o + 1]) << 8) |
           (static_cast<std::uint32_t>(b[o + 2]) << 16) |
           (static_cast<std::uint32_t>(b[o + 3]) << 24);
}

std::string lower_extension(std::string_view name) {
    const std::size_t slash = name.find_last_of("/\\");
    const std::size_t dot = name.find_last_of('.');
    if (dot == std::string_view::npos || (slash != std::string_view::npos && dot < slash))
        return {};
    std::string ext(name.substr(dot));
    for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return ext;
}
} // namespace

TEST_CASE("real data: CSX transparent index matches the original rule" *
          doctest::skip(!game_dir_available())) {
    const char* dir = std::getenv("GL_GAME_DIR");
    REQUIRE(dir != nullptr);
    auto vfs = GameVfs::mount(dir);
    REQUIRE(vfs.has_value());

    std::size_t total = 0;
    std::size_t absent = 0;
    std::size_t duplicates = 0;
    for (const auto& info : vfs->archives()) {
        const PakArchive* archive = vfs->archive(info.name);
        REQUIRE(archive != nullptr);
        for (const auto& entry : archive->entries()) {
            if (lower_extension(entry.name) != ".csx") continue;
            auto data = archive->read(entry);
            REQUIRE(data.has_value());
            if (data.value().empty()) continue;
            REQUIRE(data->size() >= 8);
            const std::uint32_t count = u32le(data.value(), 0);
            if (count == 0 || count > 256) continue;
            const std::uint32_t tc = u32le(data.value(), 4);
            std::size_t matches = 0;
            std::size_t first = 0;
            for (std::uint32_t i = 0; i < count; ++i) {
                if (u32le(data.value(), 8 + 4 * static_cast<std::size_t>(i)) == tc) {
                    if (matches == 0) first = i;
                    ++matches;
                }
            }
            ++total;
            if (matches == 0) ++absent;
            if (matches > 1) {
                ++duplicates;
                auto img = decode_csx(data.value());
                REQUIRE(img.has_value());
                CHECK(img->transparent_index == first);
            }
        }
    }
    MESSAGE("csx total=" << total << " absent=" << absent << " duplicates=" << duplicates);
    CHECK(total == 19704);
    CHECK(absent == 252);
    CHECK(duplicates == 5);
}

TEST_CASE("real data: CSX samples use transparent index zero on a miss" *
          doctest::skip(!game_dir_available())) {
    const char* dir = std::getenv("GL_GAME_DIR");
    REQUIRE(dir != nullptr);
    auto vfs = GameVfs::mount(dir);
    REQUIRE(vfs.has_value());
    const char* paths[] = {
        "engineres/gpanel/anim/bar_ap.csx",
        "engineres/interface/console_fon.csx",
        "levels/pack/l10_1/bitmaps/minimap.csx",
        "levels/pack/l10_1/bitmaps/static/static_0.csx",
    };
    for (const char* path : paths) {
        auto data = vfs->read(path);
        REQUIRE_MESSAGE(data.has_value(), path);
        auto img = decode_csx(data.value());
        REQUIRE_MESSAGE(img.has_value(), path);
        CHECK_MESSAGE(img->transparent_index == 0, path);
    }
}
