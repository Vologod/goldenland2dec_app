#pragma once
#include "gl/game/level.hpp"
#include <array>
#include <cstdint>
#include <span>
#include <vector>

namespace gl::game {

struct CellMaskSelection {
    std::array<std::uint8_t, 4> applies{};
    std::array<std::uint16_t, 4> mask_index{{0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF}};
    std::array<std::uint8_t, 4> alt{};
};

CellMaskSelection select_cell_mask(const MaskCellGrid &grid, int cell_x, int cell_y,
                                   int person_cell_x);
std::vector<CellMaskSelection> select_column_masks(const MaskCellGrid &grid, int cell_x0,
                                                   int cell_x1, int cell_y,
                                                   int person_cell_x);

} // namespace gl::game
