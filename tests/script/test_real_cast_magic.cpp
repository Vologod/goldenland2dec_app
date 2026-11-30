#include "gl/assets/cp1251.hpp"
#include "gl/assets/cs.hpp"
#include "gl/assets/vfs.hpp"

#include <cstdlib>
#include <doctest/doctest.h>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {
bool game_dir_available() { return std::getenv("GL_GAME_DIR") != nullptr; }

struct CastCall {
    std::string name;
    std::int32_t x = 0;
    std::int32_t y = 0;
};

std::vector<CastCall> casts_in(std::span<const gl::assets::CsNode> nodes) {
    std::vector<CastCall> calls;
    for (const gl::assets::CsNode& node : nodes) {
        if (node.opcode != 48 || node.value != 33554434.0) continue;
        const auto arg = [&](std::size_t index) -> const gl::assets::CsNode& {
            return nodes[static_cast<std::size_t>(node.args[index])];
        };
        const gl::assets::CsNode& name = arg(0);
        const gl::assets::CsNode& x = arg(1);
        const gl::assets::CsNode& y = arg(2);
        REQUIRE(name.opcode == 22);
        REQUIRE(x.opcode == 24);
        REQUIRE(y.opcode == 24);
        calls.push_back(CastCall{name.text, static_cast<std::int32_t>(x.value),
                                 static_cast<std::int32_t>(y.value)});
    }
    return calls;
}

std::vector<CastCall> casts_in_file(gl::assets::GameVfs& vfs, std::string_view path) {
    auto data = vfs.read(path);
    REQUIRE(data.has_value());
    auto nodes = gl::assets::parse_cs(data.value());
    REQUIRE(nodes.has_value());
    return casts_in(nodes.value());
}
} // namespace

TEST_CASE("real cast magic: shipped dialogs contain the seven visual casts" *
          doctest::skip(!game_dir_available())) {
    const char* dir = std::getenv("GL_GAME_DIR");
    REQUIRE(dir != nullptr);
    auto vfs = gl::assets::GameVfs::mount(dir);
    REQUIRE(vfs.has_value());

    const auto nature = casts_in_file(
        vfs.value(), "scripts/dialogs/l12_2.p234_nature_wizard.d234.age.cs");
    REQUIRE(nature.size() == 1);
    CHECK(nature[0].name == "vis_light");
    CHECK(nature[0].x == 342);
    CHECK(nature[0].y == 1152);

    const auto ghost = casts_in_file(
        vfs.value(), "scripts/dialogs/l2_1/l0.p358_good_ghost.d358.age.cs");
    REQUIRE(ghost.size() == 1);
    CHECK(ghost[0].name == "vis_gods");
    CHECK(ghost[0].x == 804);
    CHECK(ghost[0].y == 531);

    const auto soul = casts_in_file(
        vfs.value(), "scripts/dialogs/scen2/l37_1_soul_1.age.cs");
    REQUIRE(soul.size() == 1);
    CHECK(soul[0].name == "vis_elementals");
    CHECK(soul[0].x == 1032);
    CHECK(soul[0].y == 729);

    const auto belobog = casts_in_file(
        vfs.value(), "scripts/dialogs/scen2/l93_4.p286_belobog.d286.age.cs");
    REQUIRE(belobog.size() == 1);
    CHECK(belobog[0].name == "vis_light");
    CHECK(belobog[0].x == 888);
    CHECK(belobog[0].y == 1035);

    const auto volkodlak = casts_in_file(
        vfs.value(),
        "scripts/dialogs/zlato_czen_1/l62.p114_volkodlak_human.d114.age.cs");
    REQUIRE(volkodlak.size() == 3);
    for (const CastCall& call : volkodlak) {
        CHECK(call.name == "vis_dark");
        CHECK(call.x == 624);
        CHECK(call.y == 369);
    }
}
