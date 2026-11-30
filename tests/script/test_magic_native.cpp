#include "gl/assets/cs.hpp"
#include "gl/game/game_script_host.hpp"
#include "gl/script/globals.hpp"
#include "gl/script/native_registry.hpp"
#include "gl/script/script_vm.hpp"

#include <doctest/doctest.h>
#include <array>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
constexpr std::uint32_t kCastMagic = 0x2000002;

gl::assets::CsNode make_node(std::int32_t opcode) {
    gl::assets::CsNode node;
    node.opcode = opcode;
    return node;
}
gl::assets::CsNode make_num(double value) {
    auto node = make_node(24);
    node.value = value;
    return node;
}
gl::assets::CsNode make_str(std::string text) {
    auto node = make_node(22);
    node.text = std::move(text);
    return node;
}
gl::assets::CsNode make_str_var(std::string text) {
    auto node = make_node(23);
    node.text = std::move(text);
    return node;
}
gl::assets::CsNode make_assign(std::int32_t dest, std::int32_t source, std::int32_t next) {
    auto node = make_node(50);
    node.a = dest;
    node.b = source;
    node.d = next;
    return node;
}
gl::assets::CsNode make_func(std::uint32_t id,
                             std::initializer_list<std::int32_t> args) {
    auto node = make_node(48);
    node.value = static_cast<double>(id);
    std::size_t i = 0;
    for (std::int32_t arg : args)
        if (i < node.args.size()) node.args[i++] = arg;
    return node;
}
gl::assets::CsNode make_jmp() {
    auto node = make_node(49);
    node.c = -1;
    node.d = -1;
    return node;
}
} // namespace

TEST_CASE("LE_CastMagic is supported and returns zero") {
    const auto* info = gl::script::NativeRegistry::find(kCastMagic);
    REQUIRE(info != nullptr);
    CHECK(info->support == gl::script::NativeSupport::supported);
    CHECK(info->arity == 3);

    gl::script::NativeServices services;
    std::string name;
    std::int32_t x = -1;
    std::int32_t y = -1;
    services.magic.cast = [&](std::string_view value, std::int32_t px, std::int32_t py) {
        name = std::string(value);
        x = px;
        y = py;
    };
    const gl::script::Value name_arg = std::string("vis_light");
    const gl::script::Value x_arg = std::int32_t{342};
    const gl::script::Value y_arg = std::int32_t{1152};
    const std::array<gl::script::Value, 3> args{name_arg, x_arg, y_arg};
    const gl::script::Value result =
        gl::script::NativeRegistry::call(*info, args, services);
    CHECK(name == "vis_light");
    CHECK(x == 342);
    CHECK(y == 1152);
    CHECK(std::get<std::int32_t>(result) == 0);
}

TEST_CASE("LE_CastMagic rejects malformed arguments") {
    gl::script::NativeServices services;
    bool called = false;
    std::vector<std::string> messages;
    services.log = [&](std::string_view text) { messages.emplace_back(text); };
    services.magic.cast = [&](std::string_view, std::int32_t, std::int32_t) { called = true; };
    const gl::script::Value name_arg = std::string("vis_light");
    const std::array<gl::script::Value, 1> args{name_arg};
    const gl::script::Value result = gl::script::NativeRegistry::call(
        *gl::script::NativeRegistry::find(kCastMagic), args, services);
    CHECK_FALSE(called);
    CHECK(std::get<std::int32_t>(result) == 0);
    REQUIRE(messages.size() == 1);
    CHECK(messages.front().find("LE_CastMagic") != std::string::npos);
}

TEST_CASE("vm: LE_CastMagic dispatch reaches the magic service") {
    std::vector<gl::assets::CsNode> nodes(7);
    nodes[0] = make_assign(1, 2, 4);
    nodes[1] = make_str_var("result");
    nodes[2] = make_func(kCastMagic, {3, 5, 6});
    nodes[3] = make_str("vis_light");
    nodes[4] = make_jmp();
    nodes[5] = make_num(342.0);
    nodes[6] = make_num(1152.0);

    gl::script::NativeServices services;
    std::string name;
    std::int32_t x = -1;
    std::int32_t y = -1;
    services.magic.cast = [&](std::string_view value, std::int32_t px, std::int32_t py) {
        name = std::string(value);
        x = px;
        y = py;
    };
    gl::game::GameScriptHost host(services);
    gl::script::ScriptVm vm(std::move(nodes), host);
    vm.set_globals(std::vector<gl::script::ScriptGlobal>{
        gl::script::ScriptGlobal{"int", "result", std::int32_t{0}}});
    vm.restart(true);
    while (vm.step()) {
    }
    CHECK_FALSE(vm.failed());
    CHECK(name == "vis_light");
    CHECK(x == 342);
    CHECK(y == 1152);
}
