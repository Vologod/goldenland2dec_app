#include "gl/assets/vfs.hpp"
#include "gl/game/door_runtime.hpp"
#include "gl/game/level.hpp"
#include "gl/game/mask_selection.hpp"

#include <algorithm>
#include <cstdlib>
#include <doctest/doctest.h>

namespace {
bool game_dir_available() { return std::getenv("GL_GAME_DIR") != nullptr; }

const gl::game::LevelDoor *find_door(const gl::game::Level &level, std::string_view name) {
    const auto it = std::find_if(level.doors.begin(), level.doors.end(),
                                 [name](const gl::game::LevelDoor &door) {
                                     return door.name == name;
                                 });
    return it == level.doors.end() ? nullptr : &*it;
}
} // namespace

TEST_CASE("real l10_1 closes door cells at load" * doctest::skip(!game_dir_available())) {
    auto vfs = gl::assets::GameVfs::mount(std::getenv("GL_GAME_DIR"));
    REQUIRE(vfs.has_value());
    auto level = gl::game::load_level(vfs.value(), "l10_1");
    REQUIRE(level.has_value());

    const gl::game::LevelDoor *door = find_door(level.value(), "door_storozhka");
    REQUIRE(door != nullptr);
    CHECK(door->state == 0);
    REQUIRE_FALSE(door->cells.empty());
    for (const auto &cell : door->cells)
        CHECK_FALSE(level->walkable.is_walkable(cell.first, cell.second));

    gl::game::DoorRuntime runtime;
    runtime.reset(level->doors);
    CHECK(runtime.set("door_storozhka", 1, level->walkable));
    for (const auto &cell : door->cells)
        CHECK(level->walkable.is_walkable(cell.first, cell.second));
    CHECK(runtime.set("door_storozhka", 0, level->walkable));
    for (const auto &cell : door->cells)
        CHECK_FALSE(level->walkable.is_walkable(cell.first, cell.second));
    CHECK_FALSE(runtime.set("door_missing", 1, level->walkable));
}

TEST_CASE("real l6_2_2 door statics follow open state" * doctest::skip(!game_dir_available())) {
    auto vfs = gl::assets::GameVfs::mount(std::getenv("GL_GAME_DIR"));
    REQUIRE(vfs.has_value());
    auto level = gl::game::load_level(vfs.value(), "l6_2_2");
    REQUIRE(level.has_value());

    auto static_named = [&](std::string_view name) -> const gl::game::LevelStatic * {
        for (const auto &s : level->statics)
            if (s.name == name) return &s;
        return nullptr;
    };
    const auto *open = static_named("L6_2_2_static_1");
    REQUIRE(open != nullptr);
    CHECK((open->flags & 2u) == 0);
    const auto *closed = static_named("L6_2_2_static_4");
    REQUIRE(closed != nullptr);
    CHECK((closed->flags & 2u) != 0);

    const gl::game::LevelDoor *door = find_door(level.value(), "door_to_holl");
    REQUIRE(door != nullptr);
    CHECK(door->visual_open());
    CHECK(door->alt_cells.size() == 133);
}

TEST_CASE("real l6_2_2 mask selection is per frame column" *
          doctest::skip(!game_dir_available())) {
    auto vfs = gl::assets::GameVfs::mount(std::getenv("GL_GAME_DIR"));
    REQUIRE(vfs.has_value());
    auto level = gl::game::load_level(vfs.value(), "l6_2_2");
    REQUIRE(level.has_value());

    const auto col80 = gl::game::select_cell_mask(level->mask_cells, 80, 52, 81);
    for (std::size_t s = 0; s < 4; ++s) CHECK(col80.mask_index[s] != 60);
    const auto col82 = gl::game::select_cell_mask(level->mask_cells, 82, 52, 81);
    bool found60 = false;
    for (std::size_t s = 0; s < 4; ++s)
        if (col82.mask_index[s] == 60) found60 = true;
    CHECK(found60);
    const auto columns =
        gl::game::select_column_masks(level->mask_cells, 80, 82, 52, 81);
    REQUIRE(columns.size() == 3);
    for (std::size_t s = 0; s < 4; ++s) {
        CHECK(columns[0].mask_index[s] != 60);
        CHECK(columns[2].mask_index[s] == col82.mask_index[s]);
    }
}

TEST_CASE("real l10_1_2 starts with an open door" * doctest::skip(!game_dir_available())) {
    auto vfs = gl::assets::GameVfs::mount(std::getenv("GL_GAME_DIR"));
    REQUIRE(vfs.has_value());
    auto level = gl::game::load_level(vfs.value(), "l10_1_2");
    REQUIRE(level.has_value());

    const gl::game::LevelDoor *door = find_door(level.value(), "door_1");
    REQUIRE(door != nullptr);
    CHECK(door->state == 1);
    REQUIRE_FALSE(door->cells.empty());
    for (const auto &cell : door->cells)
        CHECK(level->walkable.is_walkable(cell.first, cell.second));
}
