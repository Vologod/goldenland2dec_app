#include "gl/game/door_runtime.hpp"

#include <algorithm>
#include <string>

namespace gl::game {
std::optional<LevelDoor> resolve_level_door(const gl::assets::SefDoor &door,
                                            std::span<const gl::assets::LvlDoor> lvl_doors,
                                            std::span<const gl::assets::LvlCellGroup> cell_groups) {
    const auto lvl_door =
        std::find_if(lvl_doors.begin(), lvl_doors.end(),
                     [&](const gl::assets::LvlDoor &candidate) {
                         return candidate.name == door.name;
                     });
    if (lvl_door == lvl_doors.end())
        return std::nullopt;
    const auto group =
        std::find_if(cell_groups.begin(), cell_groups.end(),
                     [&](const gl::assets::LvlCellGroup &candidate) {
                         return candidate.name == lvl_door->cell_group;
                     });
    if (group == cell_groups.end())
        return std::nullopt;

    LevelDoor resolved;
    resolved.name = door.name;
    resolved.state = door.is_opened;
    resolved.static_name = lvl_door->static_name;
    resolved.inverted = door.is_inversed != 0;
    resolved.cells.reserve(group->cells.size());
    for (const auto &cell : group->cells)
        resolved.cells.emplace_back(static_cast<std::int32_t>(cell.first),
                                    static_cast<std::int32_t>(cell.second));
    const auto alt_group =
        std::find_if(cell_groups.begin(), cell_groups.end(),
                     [&](const gl::assets::LvlCellGroup &candidate) {
                         return candidate.name == lvl_door->alt_group;
                     });
    if (alt_group != cell_groups.end()) {
        resolved.alt_cells.reserve(alt_group->cells.size());
        for (const auto &cell : alt_group->cells)
            resolved.alt_cells.emplace_back(static_cast<std::int32_t>(cell.first),
                                            static_cast<std::int32_t>(cell.second));
    }
    return resolved;
}

void apply_door_state(const LevelDoor &door, WalkGrid &grid) {
    const bool open = door.state != 0;
    for (const auto &cell : door.cells)
        grid.set_walkable(cell.first, cell.second, open);
}

bool apply_door_static(const LevelDoor &door, std::span<LevelStatic> statics) {
    bool found = false;
    for (LevelStatic &object : statics) {
        if (object.name != door.static_name) continue;
        found = true;
        if (door.visual_open())
            object.flags &= ~2u;
        else
            object.flags |= 2u;
    }
    return found;
}

void rebuild_door_masks(std::span<const LevelDoor> doors, MaskCellGrid &grid) {
    if (grid.width <= 0 || grid.height <= 0) return;
    grid.alt.assign(static_cast<std::size_t>(grid.width) * grid.height, 0);
    for (const LevelDoor &door : doors) {
        if (door.visual_open()) continue;
        for (const auto &cell : door.alt_cells) {
            if (cell.first < 0 || cell.second < 0) continue;
            const int x = cell.first / 2;
            const int y = cell.second / 2;
            if (x >= grid.width || y >= grid.height) continue;
            grid.alt[static_cast<std::size_t>(y) * grid.width + x] = 1;
        }
    }
}

void DoorRuntime::reset(std::span<const LevelDoor> doors) {
    doors_.assign(doors.begin(), doors.end());
}

bool DoorRuntime::set(std::string_view name, std::int32_t state, WalkGrid &grid) {
    for (LevelDoor &door : doors_) {
        if (door.name != name)
            continue;
        door.state = state;
        apply_door_state(door, grid);
        return true;
    }
    return false;
}

const LevelDoor *DoorRuntime::find(std::string_view name) const {
    for (const LevelDoor &door : doors_)
        if (door.name == name)
            return &door;
    return nullptr;
}
} // namespace gl::game
