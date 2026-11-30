#include "gl/game/magic_runtime.hpp"
#include "gl/assets/cp1251.hpp"
#include "gl/assets/vfs.hpp"
#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string_view>
#include <vector>

namespace {
void put_u32(std::vector<std::uint8_t>& out, std::uint32_t value) {
    for (int i = 0; i < 4; ++i)
        out.push_back(static_cast<std::uint8_t>((value >> (8 * i)) & 0xFF));
}
void put_string(std::vector<std::uint8_t>& out, std::string_view text) {
    put_u32(out, static_cast<std::uint32_t>(text.size()));
    out.insert(out.end(), text.begin(), text.end());
}

std::vector<std::uint8_t> one_mdf(std::uint32_t timeline) {
    constexpr std::array<std::size_t, 7> kHeaderOrder{2, 0, 1, 3, 4, 5, 6};
    constexpr std::array<std::size_t, 10> kKeyOrder{2, 3, 5, 9, 6, 1, 4, 7, 8, 0};
    std::vector<std::uint8_t> out;
    out.insert(out.end(), {'M', 'D', 'F', ' '});
    put_u32(out, timeline);
    for (int block = 0; block < 5; ++block) {
        const bool has_record = block == 2;
        put_u32(out, has_record ? 1u : 0u);
        if (!has_record) continue;
        std::array<std::uint32_t, 7> header{};
        header[2] = 14;
        for (std::size_t slot : kHeaderOrder) put_u32(out, header[slot]);
        put_string(out, "");
        put_string(out, "visualization\\light_b.csx");
        put_u32(out, 2);
        for (int key = 0; key < 2; ++key) {
            std::array<std::uint32_t, 10> words{};
            if (key == 0) {
                const float delay = 76.92308f;
                std::memcpy(&words[0x04 / 4], &delay, sizeof(delay));
                words[0x14 / 4] = 128;
            } else {
                words[0x24 / 4] = 13;
            }
            for (std::size_t slot : kKeyOrder) put_u32(out, words[slot]);
        }
    }
    put_u32(out, 1);
    return out;
}

bool game_dir_available() { return std::getenv("GL_GAME_DIR") != nullptr; }
} // namespace

TEST_CASE("magic catalog: loads once and caches") {
    int loads = 0;
    gl::game::MagicCatalog catalog([&](std::string_view name) -> gl::Result<gl::assets::Bytes> {
        ++loads;
        CHECK(name == "vis_light");
        return one_mdf(1000);
    });
    auto first = catalog.load("vis_light");
    REQUIRE(first.has_value());
    auto second = catalog.load("vis_light");
    REQUIRE(second.has_value());
    CHECK(first.value() == second.value());
    CHECK(loads == 1);
    CHECK(first.value()->timeline_ms == 1000);
}

TEST_CASE("magic catalog: propagates loader errors without caching") {
    int loads = 0;
    gl::game::MagicCatalog catalog([&](std::string_view) -> gl::Result<gl::assets::Bytes> {
        ++loads;
        return gl::Error{gl::ErrorCode::io, "missing"};
    });
    auto first = catalog.load("nope");
    REQUIRE_FALSE(first.has_value());
    CHECK(first.error().code == gl::ErrorCode::io);
    REQUIRE_FALSE(catalog.load("nope").has_value());
    CHECK(loads == 2);
}

TEST_CASE("magic runtime: spawns and expires after timeline plus zombie time") {
    gl::game::MagicCatalog catalog([](std::string_view) { return one_mdf(1000); });
    gl::game::MagicRuntime runtime;
    runtime.set_catalog(&catalog);

    REQUIRE(runtime.spawn("vis_light", 10, 20, 500).has_value());
    REQUIRE(runtime.active().size() == 1);
    CHECK(runtime.active()[0].name == "vis_light");
    CHECK(runtime.active()[0].x == 10);
    CHECK(runtime.active()[0].y == 20);
    CHECK(runtime.active()[0].start_ms == 500);

    runtime.update(500 + 1000 + gl::game::kMagicPostTimelineMs);
    CHECK(runtime.active().size() == 1);
    runtime.update(500 + 1000 + gl::game::kMagicPostTimelineMs + 1);
    CHECK(runtime.active().empty());
}

TEST_CASE("magic runtime: unknown definition is rejected") {
    gl::game::MagicCatalog catalog([](std::string_view) -> gl::Result<gl::assets::Bytes> {
        return gl::Error{gl::ErrorCode::format, "bad"};
    });
    gl::game::MagicRuntime runtime;
    runtime.set_catalog(&catalog);
    CHECK_FALSE(runtime.spawn("nope", 0, 0, 0).has_value());
    CHECK(runtime.active().empty());
}

TEST_CASE("magic runtime: clear removes active effects") {
    gl::game::MagicCatalog catalog([](std::string_view) { return one_mdf(1000); });
    gl::game::MagicRuntime runtime;
    runtime.set_catalog(&catalog);
    REQUIRE(runtime.spawn("vis_light", 0, 0, 0).has_value());
    runtime.clear();
    CHECK(runtime.active().empty());
}

TEST_CASE("magic catalog: reads the retail vis definitions" *
          doctest::skip(!game_dir_available())) {
    const char* dir = std::getenv("GL_GAME_DIR");
    REQUIRE(dir != nullptr);
    auto vfs = gl::assets::GameVfs::mount(dir);
    REQUIRE(vfs.has_value());
    const gl::assets::GameVfs* vfs_ptr = &vfs.value();
    auto catalog = gl::game::MagicCatalog([vfs_ptr](std::string_view name) {
        std::string path = "magic/";
        path += name;
        path += ".mdf";
        return vfs_ptr->read(gl::assets::normalize_virtual_path(path));
    });
    struct Expect { const char* name; std::uint32_t timeline; };
    for (const Expect& item : {Expect{"vis_light", 1000}, Expect{"vis_gods", 900},
                               Expect{"vis_elementals", 910}, Expect{"vis_dark", 1150}}) {
        auto def = catalog.load(item.name);
        INFO(item.name);
        REQUIRE(def.has_value());
        CHECK(def.value()->timeline_ms == item.timeline);
    }
}
