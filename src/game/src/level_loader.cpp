#include "gl/assets/csx.hpp"
#include "gl/assets/csx_frames.hpp"
#include "gl/assets/lao.hpp"
#include "gl/assets/log.hpp"
#include "gl/assets/lvl.hpp"
#include "gl/assets/sef.hpp"
#include "gl/game/door_runtime.hpp"
#include "gl/game/level.hpp"
#include "gl/game/person.hpp"
#include <algorithm>
#include <cstddef>
#include <map>
#include <new>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace gl::game {
namespace {
using namespace gl::assets;

Error contextual(Error error, std::string_view action, std::string_view path) {
    return Error{error.code,
                 std::string(action) + " '" + std::string(path) + "': " + error.message};
}

Error required(Error error, std::string_view action, std::string_view path) {
    error.code = ErrorCode::format;
    return contextual(error, action, path);
}

void warn(std::string_view message) { gl::log(gl::LogLevel::warning, message); }

std::string sef_path(std::string_view name) {
    std::string path = "levels/single/";
    path.append(name);
    path.push_back('/');
    path.append(name);
    path += ".sef";
    return path;
}

std::string lvl_path(std::string_view pack) {
    std::string path = "levels/lvl/";
    path.append(pack);
    path += ".lvl";
    return path;
}

std::string pack_path(std::string_view pack, std::string_view relative) {
    std::string path = "levels/pack/";
    path.append(pack);
    path.push_back('/');
    path.append(relative);
    return path;
}

Image to_image(const CsxImage &csx) {
    Image image;
    image.width = csx.width;
    image.height = csx.height;
    image.rgba = csx.rgba;
    return image;
}
} // namespace

Result<Level> load_level(GameVfs &vfs, std::string_view level_name) {
    try {
        if (level_name.empty())
            return Error{ErrorCode::argument, "level name is empty"};

        Level level;
        level.name = std::string(level_name);

        const std::string sef_file = sef_path(level.name);
        auto sef_data = vfs.read(sef_file);
        if (!sef_data)
            return required(sef_data.error(), "cannot read level SEF", sef_file);
        auto sef = parse_sef(sef_data.value());
        if (!sef)
            return contextual(sef.error(), "cannot parse level SEF", sef_file);
        level.pack = sef->pack;
        level.entrances = sef->entrances;
        if (level.pack.empty())
            return Error{ErrorCode::format, "level SEF '" + sef_file + "' has an empty pack"};

        const std::string lvl_file = lvl_path(level.pack);
        auto lvl_data = vfs.read(lvl_file);
        if (!lvl_data)
            return required(lvl_data.error(), "cannot read level LVL", lvl_file);
        auto lvl = parse_lvl(lvl_data.value());
        if (!lvl)
            return contextual(lvl.error(), "cannot parse level LVL", lvl_file);
        level.walkable = build_walk_grid(lvl.value());
        level.triggers = lvl->triggers;
        level.environment = lvl->environment;

        level.doors.reserve(sef->doors.size());
        for (const SefDoor& sef_door : sef->doors) {
            auto door = resolve_level_door(sef_door, lvl->doors, lvl->cell_groups);
            if (!door) {
                warn("level '" + level.name + "': door '" + sef_door.name +
                     "' has no matching LVL BLK_DOOR cell group");
                continue;
            }
            apply_door_state(*door, level.walkable);
            level.doors.push_back(std::move(*door));
        }

        level.mask_cells.width = static_cast<int>(lvl->chunk_width);
        level.mask_cells.height = static_cast<int>(lvl->chunk_height);
        level.mask_cells.cells.resize(
            static_cast<std::size_t>(level.mask_cells.width) * level.mask_cells.height);
        for (std::uint32_t cx = 0; cx < lvl->chunk_width; ++cx) {
            for (std::uint32_t cy = 0; cy < lvl->chunk_height; ++cy) {
                const auto& chunk =
                    lvl->chunks[static_cast<std::size_t>(cx) * lvl->chunk_height + cy];
                auto& cell =
                    level.mask_cells.cells[static_cast<std::size_t>(cy) * level.mask_cells.width +
                                           cx];
                for (std::size_t s = 0; s < 4; ++s) {
                    cell[s].flags = static_cast<std::uint32_t>(chunk[s].relief) |
                                    (static_cast<std::uint32_t>(chunk[s].sound) << 16);
                    cell[s].mask = chunk[s].mask;
                }
            }
        }
        level.mask_numbers.reserve(lvl->masks.size());
        for (const LvlMask& mask : lvl->masks) level.mask_numbers.push_back(mask.number);

        rebuild_door_masks(level.doors, level.mask_cells);

        const std::string background_file = pack_path(level.pack, "bitmaps/layer.jpg");
        auto background_data = vfs.read(background_file);
        if (!background_data)
            return required(background_data.error(), "cannot read level background",
                            background_file);
        auto background = decode_image(background_data.value());
        if (!background)
            return contextual(background.error(), "cannot decode level background",
                              background_file);
        level.background = std::move(background.value());
        level.width = level.background.width;
        level.height = level.background.height;

        if (level.width != lvl->map_size.pixel_width ||
            level.height != lvl->map_size.pixel_height) {
            warn("level '" + level.name + "': background size " + std::to_string(level.width) +
                 "x" + std::to_string(level.height) + " does not match LVL map size " +
                 std::to_string(lvl->map_size.pixel_width) + "x" +
                 std::to_string(lvl->map_size.pixel_height));
        }

        level.masks.reserve(lvl->masks.size());
        for (std::size_t mask_index = 0; mask_index < lvl->masks.size(); ++mask_index) {
            const LvlMask &mask = lvl->masks[mask_index];
            const std::string path = pack_path(
                level.pack, "bitmaps/masks/mask_" + std::to_string(mask.number) + ".csx");
            auto data = vfs.read(path);
            if (!data) {
                warn("level '" + level.name + "': " +
                     contextual(data.error(), "skipping mask", path).message);
                continue;
            }
            auto csx = decode_csx(data.value());
            if (!csx) {
                warn("level '" + level.name + "': " +
                     contextual(csx.error(), "skipping mask", path).message);
                continue;
            }
            LevelMask object;
            object.index = static_cast<std::uint32_t>(mask_index);
            object.number = mask.number;
            object.x = static_cast<std::int32_t>(mask.x);
            object.y = static_cast<std::int32_t>(mask.y);
            object.flags = mask.flags;
            object.image = to_image(csx.value());
            if ((mask.flags & 1u) != 0) {
                const std::string alt_path = pack_path(
                    level.pack,
                    "bitmaps/masks/alt/mask_" + std::to_string(mask.number) + ".csx");
                auto alt_data = vfs.read(alt_path);
                if (!alt_data) {
                    warn("level '" + level.name + "': " +
                         contextual(alt_data.error(), "skipping alt mask", alt_path).message);
                } else {
                    auto alt_csx = decode_csx(alt_data.value());
                    if (!alt_csx) {
                        warn("level '" + level.name + "': " +
                             contextual(alt_csx.error(), "skipping alt mask", alt_path).message);
                    } else {
                        object.alt_image = to_image(alt_csx.value());
                    }
                }
            }
            level.masks.push_back(std::move(object));
        }

        level.statics.reserve(lvl->statics.size());
        for (const auto &description : lvl->statics) {
            const std::string path = pack_path(
                level.pack, "bitmaps/static/static_" + std::to_string(description.number) + ".csx");
            auto data = vfs.read(path);
            if (!data) {
                warn("level '" + level.name +
                     "': " + contextual(data.error(), "skipping static", path).message);
                continue;
            }
            auto csx = decode_csx(data.value());
            if (!csx) {
                warn("level '" + level.name +
                     "': " + contextual(csx.error(), "skipping static", path).message);
                continue;
            }
            LevelStatic object;
            object.number = description.number;
            object.x = description.x;
            object.y = description.y;
            object.image = to_image(csx.value());
            object.name = description.name;
            object.flags = static_cast<std::uint32_t>(description.param1) |
                           (static_cast<std::uint32_t>(description.param2) << 16);
            level.statics.push_back(std::move(object));
        }
        for (const LevelDoor &door : level.doors) {
            if (!apply_door_static(door, level.statics))
                warn("level '" + level.name + "': door '" + door.name +
                     "' has no matching static '" + door.static_name + "'");
        }

        std::vector<LaoInfo> lao;
        if (!lvl->animations.empty()) {
            const std::string lao_file =
                pack_path(level.pack, "data/animated/" + level.pack + ".lao");
            auto lao_data = vfs.read(lao_file);
            if (!lao_data) {
                warn("level '" + level.name +
                     "': " + contextual(lao_data.error(), "skipping animations", lao_file).message);
            } else {
                auto parsed = parse_lao(lao_data.value());
                if (!parsed) {
                    warn("level '" + level.name + "': " +
                         contextual(parsed.error(), "skipping animations", lao_file).message);
                } else {
                    lao = std::move(parsed.value());
                }
            }
        }

        if (!lao.empty()) {
            std::map<std::uint32_t, std::size_t> index_by_number;
            std::set<std::uint32_t> failed;
            level.animations.reserve(lvl->animations.size());
            for (const LvlDescription &description : lvl->animations) {
                auto known = index_by_number.find(description.number);
                if (known != index_by_number.end()) {
                    LevelAnimation animation = level.animations[known->second];
                    animation.x = description.x;
                    animation.y = description.y;
                    level.animations.push_back(std::move(animation));
                    continue;
                }
                if (failed.count(description.number) != 0) continue;
                const std::string path = pack_path(
                    level.pack,
                    "bitmaps/animated/anim_" + std::to_string(description.number) + ".csx");
                auto data = vfs.read(path);
                if (!data) {
                    warn("level '" + level.name + "': " +
                         contextual(data.error(), "skipping animation", path).message);
                    failed.insert(description.number);
                    continue;
                }
                auto csx = decode_csx(data.value());
                if (!csx) {
                    warn("level '" + level.name + "': " +
                         contextual(csx.error(), "skipping animation", path).message);
                    failed.insert(description.number);
                    continue;
                }
                const std::size_t index =
                    std::min<std::size_t>(description.number, lao.size() - 1);
                auto frames = slice_csx_frames(csx.value(), lao[index].height);
                if (!frames) {
                    warn("level '" + level.name + "': " +
                         contextual(frames.error(), "skipping animation", path).message);
                    failed.insert(description.number);
                    continue;
                }
                LevelAnimation animation;
                animation.number = description.number;
                animation.x = description.x;
                animation.y = description.y;
                animation.delay_ms = lao[index].delay;
                animation.frames = std::move(frames.value());
                index_by_number[description.number] = level.animations.size();
                level.animations.push_back(std::move(animation));
            }
        }

        auto persons = load_persons(vfs, level.name);
        if (!persons)
            return contextual(persons.error(), "cannot load level persons", sef_file);
        level.persons = std::move(persons.value());

        return level;
    } catch (const std::bad_alloc &) {
        return Error{ErrorCode::format, "level allocation failed"};
    }
}
} // namespace gl::game
