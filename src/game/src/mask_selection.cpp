#include "gl/game/mask_selection.hpp"
#include <algorithm>

namespace gl::game {

CellMaskSelection select_cell_mask(const MaskCellGrid &grid, int cell_x, int cell_y,
                                   int person_cell_x) {
    CellMaskSelection result;
    const auto *cell = grid.at(cell_x, cell_y);
    if (cell == nullptr)
        return result;

    for (std::size_t sub = 0; sub < 4; ++sub) {
        const std::uint16_t id = (*cell)[sub].mask;
        if (id == 0xFFFF)
            continue;

        bool right = false;
        for (int x = cell_x; x < grid.width; ++x) {
            const auto *scan = grid.at(x, cell_y);
            if (scan == nullptr)
                break;
            const MaskSubcell &s = (*scan)[sub];
            if ((s.flags & 1u) == 0 || s.mask != id)
                break;
            if ((s.flags & 2u) != 0 && x >= person_cell_x) {
                right = true;
                break;
            }
        }

        bool down = false;
        for (int y = cell_y; y < grid.height; ++y) {
            const auto *scan = grid.at(cell_x, y);
            if (scan == nullptr)
                break;
            const MaskSubcell &s = (*scan)[sub];
            if ((s.flags & 1u) == 0 || s.mask != id)
                break;
            if ((s.flags & 2u) != 0) {
                down = true;
                break;
            }
        }

        if (right && down) {
            result.applies[sub] = 1;
            result.mask_index[sub] = id;
            result.alt[sub] = grid.alt_at(cell_x, cell_y) ? 1 : 0;
        }
    }
    return result;
}

std::vector<CellMaskSelection> select_column_masks(const MaskCellGrid &grid, int cell_x0,
                                                   int cell_x1, int cell_y,
                                                   int person_cell_x) {
    std::vector<CellMaskSelection> columns;
    if (cell_x1 < cell_x0) return columns;
    columns.reserve(static_cast<std::size_t>(cell_x1 - cell_x0 + 1));
    for (int cx = cell_x0; cx <= cell_x1; ++cx)
        columns.push_back(select_cell_mask(grid, cx, cell_y, person_cell_x));
    return columns;
}

} // namespace gl::game
