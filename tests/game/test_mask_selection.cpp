#include "gl/game/mask_selection.hpp"
#include <doctest/doctest.h>

using namespace gl::game;

namespace {
MaskCellGrid make_grid(int w, int h, std::uint32_t flags, std::uint16_t mask) {
    MaskCellGrid grid;
    grid.width = w;
    grid.height = h;
    grid.cells.resize(static_cast<std::size_t>(w) * h);
    for (auto &cell : grid.cells)
        for (auto &sub : cell) {
            sub.flags = flags;
            sub.mask = mask;
        }
    return grid;
}
} // namespace

TEST_CASE("select_cell_mask ignores cells without a mask") {
    auto grid = make_grid(3, 3, 0, 0xFFFF);
    auto selection = select_cell_mask(grid, 1, 1, 1);
    for (std::size_t s = 0; s < 4; ++s)
        CHECK(selection.applies[s] == 0);
}

TEST_CASE("select_cell_mask requires continuation right and down") {
    auto grid = make_grid(3, 3, 1, 0);
    auto selection = select_cell_mask(grid, 1, 1, 1);
    for (std::size_t s = 0; s < 4; ++s)
        CHECK(selection.applies[s] == 0);
}

TEST_CASE("select_cell_mask applies an interior masked subcell") {
    auto grid = make_grid(3, 3, 3, 7);
    auto selection = select_cell_mask(grid, 1, 1, 1);
    for (std::size_t s = 0; s < 4; ++s) {
        CHECK(selection.applies[s] == 1);
        CHECK(selection.mask_index[s] == 7);
    }
}

TEST_CASE("select_cell_mask reports alt for door-closed cells") {
    auto grid = make_grid(3, 3, 3, 7);
    grid.alt.assign(9, 0);
    grid.alt[1 * 3 + 1] = 1;
    auto selection = select_cell_mask(grid, 1, 1, 1);
    for (std::size_t s = 0; s < 4; ++s) {
        CHECK(selection.applies[s] == 1);
        CHECK(selection.alt[s] == 1);
    }
}

TEST_CASE("select_column_masks returns per-column selections") {
    auto grid = make_grid(3, 2, 3, 7);
    const std::vector<CellMaskSelection> columns = select_column_masks(grid, 0, 2, 0, 2);
    REQUIRE(columns.size() == 3);
    for (const CellMaskSelection &selection : columns)
        for (std::size_t s = 0; s < 4; ++s) {
            CHECK(selection.applies[s] == 1);
            CHECK(selection.mask_index[s] == 7);
        }
}

TEST_CASE("select_cell_mask requires right flags2 at or beyond person cell x") {
    auto grid = make_grid(4, 3, 1, 7);
    for (auto &sub : grid.cells[1 * 4 + 1]) sub.flags = 3;
    for (auto &sub : grid.cells[2 * 4 + 0]) sub.flags = 3;
    const auto blocked = select_cell_mask(grid, 0, 1, 2);
    for (std::size_t s = 0; s < 4; ++s) CHECK(blocked.applies[s] == 0);
    const auto allowed = select_cell_mask(grid, 0, 1, 1);
    for (std::size_t s = 0; s < 4; ++s) {
        CHECK(allowed.applies[s] == 1);
        CHECK(allowed.mask_index[s] == 7);
    }
}

TEST_CASE("select_column_masks uses the person cell x as the right boundary limit") {
    auto grid = make_grid(4, 3, 1, 7);
    for (auto &sub : grid.cells[1 * 4 + 1]) sub.flags = 3;
    for (auto &sub : grid.cells[2 * 4 + 0]) sub.flags = 3;
    const std::vector<CellMaskSelection> blocked =
        select_column_masks(grid, 0, 3, 1, 2);
    for (const CellMaskSelection &selection : blocked)
        for (std::size_t s = 0; s < 4; ++s) CHECK(selection.applies[s] == 0);
    const std::vector<CellMaskSelection> allowed =
        select_column_masks(grid, 0, 3, 1, 1);
    REQUIRE(allowed.size() == 4);
    for (std::size_t s = 0; s < 4; ++s) CHECK(allowed[0].applies[s] == 1);
}

TEST_CASE("select_cell_mask handles invalid coordinates") {
    auto grid = make_grid(2, 2, 3, 0);
    auto selection = select_cell_mask(grid, 5, 5, 5);
    for (std::size_t s = 0; s < 4; ++s)
        CHECK(selection.applies[s] == 0);
}
