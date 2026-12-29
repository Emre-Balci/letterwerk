// Tests of letter/render/glyphs.hpp.
#include <cstdint>
#include <limits>
#include <vector>

#include "letter/render/glyphs.hpp"
#include "takt/core/status.hpp"
#include "test_framework.hpp"

namespace {

[[nodiscard]] letter::Sample visible_sample(const float luminance, const letter::Rgb color) noexcept {
    letter::Sample sample{};
    sample.luminance = luminance;
    sample.alpha = 1.0F;
    sample.color = color;
    return sample;
}

[[nodiscard]] letter::Cell plain_cell(const char32_t glyph, const letter::Rgb foreground) noexcept {
    letter::Cell cell{};
    cell.glyph = glyph;
    cell.foreground = foreground;
    return cell;
}

}  // namespace

TEST_CASE(glyph_modes_reject_an_empty_grid) {
    const letter::SampleGrid grid{};
    const std::vector<std::uint8_t> levels{};
    const letter::Ramp ramp{};
    letter::Canvas canvas{};
    REQUIRE(canvas.reset(1U, 1U) == takt::Status::kOk);
    CHECK(letter::render_ramp(grid, levels, ramp, canvas) == takt::Status::kInvalidArgument);
    CHECK(canvas.empty());
    CHECK(letter::render_edges(grid, levels, ramp, 0.25F, true, canvas) == takt::Status::kInvalidArgument);
    CHECK(letter::render_blocks(grid, levels, true, canvas) == takt::Status::kInvalidArgument);
    CHECK(letter::render_braille(grid, levels, canvas) == takt::Status::kInvalidArgument);
    CHECK(canvas.empty());
}

TEST_CASE(glyphs_ramp_maps_levels_and_colours) {
    letter::SampleGrid grid{};
    REQUIRE(grid.reset(3U, 1U) == takt::Status::kOk);
    grid.at(0U, 0U) = visible_sample(0.0F, letter::Rgb{1U, 2U, 3U});
    grid.at(1U, 0U) = visible_sample(0.5F, letter::Rgb{4U, 5U, 6U});
    grid.at(2U, 0U) = visible_sample(1.0F, letter::Rgb{7U, 8U, 9U});
    const std::vector<std::uint8_t> levels{0U, 5U, 9U};
    const letter::Ramp ramp{};
    letter::Canvas canvas{};
    REQUIRE(letter::render_ramp(grid, levels, ramp, canvas) == takt::Status::kOk);
    REQUIRE(canvas.columns() == 3U);
    REQUIRE(canvas.rows() == 1U);
    CHECK((canvas.at(0U, 0U) == plain_cell(U' ', letter::Rgb{1U, 2U, 3U})));
    CHECK((canvas.at(1U, 0U) == plain_cell(U'+', letter::Rgb{4U, 5U, 6U})));
    CHECK((canvas.at(2U, 0U) == plain_cell(U'@', letter::Rgb{7U, 8U, 9U})));
}

TEST_CASE(glyphs_ramp_blanks_invisible_samples) {
    letter::SampleGrid grid{};
    REQUIRE(grid.reset(1U, 1U) == takt::Status::kOk);
    grid.at(0U, 0U) = visible_sample(1.0F, letter::Rgb{9U, 9U, 9U});
    grid.at(0U, 0U).alpha = 0.4F;
    const std::vector<std::uint8_t> levels{9U};
    const letter::Ramp ramp{};
    letter::Canvas canvas{};
    REQUIRE(letter::render_ramp(grid, levels, ramp, canvas) == takt::Status::kOk);
    CHECK(canvas.at(0U, 0U) == letter::Cell{});
}

TEST_CASE(glyphs_ramp_rejects_bad_levels) {
    letter::SampleGrid grid{};
    REQUIRE(grid.reset(2U, 1U) == takt::Status::kOk);
    grid.at(0U, 0U) = visible_sample(0.0F, letter::Rgb{});
    grid.at(1U, 0U) = visible_sample(1.0F, letter::Rgb{});
    const letter::Ramp ramp{};
    letter::Canvas canvas{};
    REQUIRE(canvas.reset(1U, 1U) == takt::Status::kOk);
    std::vector<std::uint8_t> levels{0U};
    CHECK(letter::render_ramp(grid, levels, ramp, canvas) == takt::Status::kInvalidArgument);
    CHECK(canvas.empty());
    levels = {0U, 10U};
    CHECK(letter::render_ramp(grid, levels, ramp, canvas) == takt::Status::kInvalidArgument);
    CHECK(canvas.empty());
}

TEST_CASE(glyphs_edges_vertical_step) {
    letter::SampleGrid grid{};
    REQUIRE(grid.reset(4U, 3U) == takt::Status::kOk);
    for (std::uint32_t y{0U}; y < 3U; ++y) {
        for (std::uint32_t x{0U}; x < 4U; ++x) {
            grid.at(x, y) = visible_sample((x < 2U) ? 0.0F : 1.0F, letter::Rgb{});
        }
    }
    const std::vector<std::uint8_t> levels(12U, 0U);
    const letter::Ramp ramp{};
    letter::Canvas canvas{};
    REQUIRE(letter::render_edges(grid, levels, ramp, 0.25F, true, canvas) == takt::Status::kOk);
    for (std::uint32_t y{0U}; y < 3U; ++y) {
        CHECK(canvas.at(0U, y).glyph == U' ');
        CHECK(canvas.at(1U, y).glyph == U'|');
        CHECK(canvas.at(2U, y).glyph == U'|');
        CHECK(canvas.at(3U, y).glyph == U' ');
    }
}

TEST_CASE(glyphs_edges_horizontal_step) {
    letter::SampleGrid grid{};
    REQUIRE(grid.reset(3U, 4U) == takt::Status::kOk);
    for (std::uint32_t y{0U}; y < 4U; ++y) {
        for (std::uint32_t x{0U}; x < 3U; ++x) {
            grid.at(x, y) = visible_sample((y < 2U) ? 0.0F : 1.0F, letter::Rgb{});
        }
    }
    const std::vector<std::uint8_t> levels(12U, 0U);
    const letter::Ramp ramp{};
    letter::Canvas canvas{};
    REQUIRE(letter::render_edges(grid, levels, ramp, 0.25F, true, canvas) == takt::Status::kOk);
    for (std::uint32_t x{0U}; x < 3U; ++x) {
        CHECK(canvas.at(x, 0U).glyph == U' ');
        CHECK(canvas.at(x, 1U).glyph == U'-');
        CHECK(canvas.at(x, 2U).glyph == U'-');
        CHECK(canvas.at(x, 3U).glyph == U' ');
    }
}

TEST_CASE(glyphs_edges_diagonals) {
    letter::SampleGrid grid{};
    REQUIRE(grid.reset(5U, 5U) == takt::Status::kOk);
    for (std::uint32_t y{0U}; y < 5U; ++y) {
        for (std::uint32_t x{0U}; x < 5U; ++x) {
            grid.at(x, y) = visible_sample(static_cast<float>(x + y) / 8.0F, letter::Rgb{});
        }
    }
    const std::vector<std::uint8_t> levels(25U, 0U);
    const letter::Ramp ramp{};
    letter::Canvas canvas{};
    REQUIRE(letter::render_edges(grid, levels, ramp, 0.25F, true, canvas) == takt::Status::kOk);
    CHECK(canvas.at(2U, 2U).glyph == U'/');
    for (std::uint32_t y{0U}; y < 5U; ++y) {
        for (std::uint32_t x{0U}; x < 5U; ++x) {
            grid.at(x, y) = visible_sample(static_cast<float>((4U - x) + y) / 8.0F, letter::Rgb{});
        }
    }
    REQUIRE(letter::render_edges(grid, levels, ramp, 0.25F, true, canvas) == takt::Status::kOk);
    CHECK(canvas.at(2U, 2U).glyph == U'\\');
}

TEST_CASE(glyphs_edges_without_fill) {
    letter::SampleGrid grid{};
    REQUIRE(grid.reset(4U, 3U) == takt::Status::kOk);
    for (std::uint32_t y{0U}; y < 3U; ++y) {
        for (std::uint32_t x{0U}; x < 4U; ++x) {
            grid.at(x, y) = visible_sample((x < 2U) ? 0.0F : 1.0F, letter::Rgb{});
        }
    }
    const std::vector<std::uint8_t> levels(12U, 0U);
    const letter::Ramp ramp{};
    letter::Canvas canvas{};
    REQUIRE(letter::render_edges(grid, levels, ramp, 0.25F, false, canvas) == takt::Status::kOk);
    for (std::uint32_t y{0U}; y < 3U; ++y) {
        CHECK(canvas.at(0U, y) == letter::Cell{});
        CHECK(canvas.at(1U, y).glyph == U'|');
        CHECK(canvas.at(2U, y).glyph == U'|');
        CHECK(canvas.at(3U, y) == letter::Cell{});
    }
}

TEST_CASE(glyphs_edges_rejects_bad_thresholds) {
    letter::SampleGrid grid{};
    REQUIRE(grid.reset(2U, 2U) == takt::Status::kOk);
    grid.at(0U, 0U) = visible_sample(0.0F, letter::Rgb{});
    const std::vector<std::uint8_t> levels(4U, 0U);
    const letter::Ramp ramp{};
    letter::Canvas canvas{};
    REQUIRE(canvas.reset(1U, 1U) == takt::Status::kOk);
    CHECK(letter::render_edges(grid, levels, ramp, 0.0F, true, canvas) == takt::Status::kInvalidArgument);
    CHECK(canvas.empty());
    CHECK(letter::render_edges(grid, levels, ramp, 1.6F, true, canvas) == takt::Status::kInvalidArgument);
    CHECK(canvas.empty());
    CHECK(letter::render_edges(grid, levels, ramp, std::numeric_limits<float>::quiet_NaN(), true, canvas) ==
          takt::Status::kInvalidArgument);
    CHECK(canvas.empty());
}

TEST_CASE(glyphs_blocks_colored) {
    letter::SampleGrid grid{};
    REQUIRE(grid.reset(1U, 2U) == takt::Status::kOk);
    grid.at(0U, 0U) = visible_sample(0.0F, letter::Rgb{255U, 0U, 0U});
    grid.at(0U, 1U) = visible_sample(0.0F, letter::Rgb{0U, 0U, 255U});
    const std::vector<std::uint8_t> levels{};
    letter::Canvas canvas{};
    REQUIRE(letter::render_blocks(grid, levels, true, canvas) == takt::Status::kOk);
    REQUIRE(canvas.columns() == 1U);
    REQUIRE(canvas.rows() == 1U);
    letter::Cell expected{};
    expected.glyph = 0x2580U;
    expected.foreground = letter::Rgb{255U, 0U, 0U};
    expected.background = letter::Rgb{0U, 0U, 255U};
    expected.has_background = true;
    CHECK(canvas.at(0U, 0U) == expected);
    grid.at(0U, 0U).alpha = 0.0F;
    REQUIRE(letter::render_blocks(grid, levels, true, canvas) == takt::Status::kOk);
    CHECK((canvas.at(0U, 0U) == plain_cell(0x2584U, letter::Rgb{0U, 0U, 255U})));
    grid.at(0U, 1U).alpha = 0.0F;
    REQUIRE(letter::render_blocks(grid, levels, true, canvas) == takt::Status::kOk);
    CHECK(canvas.at(0U, 0U) == letter::Cell{});
}

TEST_CASE(glyphs_blocks_on_off) {
    letter::SampleGrid grid{};
    REQUIRE(grid.reset(1U, 2U) == takt::Status::kOk);
    grid.at(0U, 0U) = visible_sample(0.0F, letter::Rgb{255U, 0U, 0U});
    grid.at(0U, 1U) = visible_sample(0.0F, letter::Rgb{0U, 0U, 255U});
    std::vector<std::uint8_t> levels{1U, 1U};
    letter::Canvas canvas{};
    REQUIRE(letter::render_blocks(grid, levels, false, canvas) == takt::Status::kOk);
    CHECK((canvas.at(0U, 0U) == plain_cell(0x2588U, letter::Rgb{128U, 0U, 128U})));
    levels = {1U, 0U};
    REQUIRE(letter::render_blocks(grid, levels, false, canvas) == takt::Status::kOk);
    CHECK((canvas.at(0U, 0U) == plain_cell(0x2580U, letter::Rgb{255U, 0U, 0U})));
    levels = {0U, 0U};
    REQUIRE(letter::render_blocks(grid, levels, false, canvas) == takt::Status::kOk);
    CHECK(canvas.at(0U, 0U) == letter::Cell{});
    levels = {0U, 2U};
    CHECK(letter::render_blocks(grid, levels, false, canvas) == takt::Status::kInvalidArgument);
    CHECK(canvas.empty());
}

TEST_CASE(glyphs_blocks_rejects_an_odd_height) {
    letter::SampleGrid grid{};
    REQUIRE(grid.reset(1U, 3U) == takt::Status::kOk);
    const std::vector<std::uint8_t> levels{};
    letter::Canvas canvas{};
    REQUIRE(canvas.reset(1U, 1U) == takt::Status::kOk);
    CHECK(letter::render_blocks(grid, levels, true, canvas) == takt::Status::kInvalidArgument);
    CHECK(canvas.empty());
}

TEST_CASE(glyphs_braille_dots) {
    letter::SampleGrid grid{};
    REQUIRE(grid.reset(2U, 4U) == takt::Status::kOk);
    for (std::uint32_t y{0U}; y < 4U; ++y) {
        for (std::uint32_t x{0U}; x < 2U; ++x) {
            grid.at(x, y) = visible_sample(0.0F, letter::Rgb{});
        }
    }
    std::vector<std::uint8_t> levels(8U, 1U);
    letter::Canvas canvas{};
    REQUIRE(letter::render_braille(grid, levels, canvas) == takt::Status::kOk);
    REQUIRE(canvas.columns() == 1U);
    REQUIRE(canvas.rows() == 1U);
    CHECK(canvas.at(0U, 0U).glyph == 0x28FFU);
    levels.assign(8U, 0U);
    levels[0U] = 1U;
    REQUIRE(letter::render_braille(grid, levels, canvas) == takt::Status::kOk);
    CHECK(canvas.at(0U, 0U).glyph == 0x2801U);
    levels.assign(8U, 0U);
    levels[7U] = 1U;
    REQUIRE(letter::render_braille(grid, levels, canvas) == takt::Status::kOk);
    CHECK(canvas.at(0U, 0U).glyph == 0x2880U);
    levels.assign(8U, 0U);
    levels[6U] = 1U;
    REQUIRE(letter::render_braille(grid, levels, canvas) == takt::Status::kOk);
    CHECK(canvas.at(0U, 0U).glyph == 0x2840U);
    levels.assign(8U, 0U);
    REQUIRE(letter::render_braille(grid, levels, canvas) == takt::Status::kOk);
    CHECK(canvas.at(0U, 0U) == letter::Cell{});
    CHECK(canvas.at(0U, 0U).glyph == U' ');
    for (std::uint32_t y{0U}; y < 4U; ++y) {
        for (std::uint32_t x{0U}; x < 2U; ++x) {
            const letter::Rgb color{(((y * 2U) + x) % 2U) == 0U ? letter::Rgb{10U, 20U, 30U}
                                                                 : letter::Rgb{20U, 40U, 60U}};
            grid.at(x, y) = visible_sample(0.0F, color);
        }
    }
    levels.assign(8U, 1U);
    REQUIRE(letter::render_braille(grid, levels, canvas) == takt::Status::kOk);
    CHECK(canvas.at(0U, 0U).glyph == 0x28FFU);
    CHECK((canvas.at(0U, 0U).foreground == letter::Rgb{15U, 30U, 45U}));
}

TEST_CASE(glyphs_braille_rejects_bad_sizes) {
    letter::SampleGrid grid{};
    REQUIRE(grid.reset(3U, 4U) == takt::Status::kOk);
    std::vector<std::uint8_t> levels(12U, 0U);
    letter::Canvas canvas{};
    REQUIRE(canvas.reset(1U, 1U) == takt::Status::kOk);
    CHECK(letter::render_braille(grid, levels, canvas) == takt::Status::kInvalidArgument);
    CHECK(canvas.empty());
    REQUIRE(grid.reset(2U, 3U) == takt::Status::kOk);
    levels.assign(6U, 0U);
    CHECK(letter::render_braille(grid, levels, canvas) == takt::Status::kInvalidArgument);
    CHECK(canvas.empty());
}

TEST_CASE(glyphs_edges_clamp_without_wrapping) {
    letter::SampleGrid grid{};
    REQUIRE(grid.reset(3U, 1U) == takt::Status::kOk);
    grid.at(0U, 0U) = visible_sample(1.0F, letter::Rgb{});
    grid.at(1U, 0U) = visible_sample(0.0F, letter::Rgb{});
    grid.at(2U, 0U) = visible_sample(0.0F, letter::Rgb{});
    const std::vector<std::uint8_t> levels{0U, 0U, 0U};
    const letter::Ramp ramp{};
    letter::Canvas canvas{};
    REQUIRE(letter::render_edges(grid, levels, ramp, 0.25F, true, canvas) == takt::Status::kOk);
    CHECK(canvas.at(0U, 0U).glyph == U'|');
}

TEST_CASE(glyphs_check_every_level) {
    letter::SampleGrid grid{};
    REQUIRE(grid.reset(2U, 2U) == takt::Status::kOk);
    const std::vector<std::uint8_t> levels{0U, 12U, 0U, 0U};
    const letter::Ramp ramp{};
    letter::Canvas canvas{};
    REQUIRE(canvas.reset(2U, 2U) == takt::Status::kOk);
    CHECK(letter::render_ramp(grid, levels, ramp, canvas) == takt::Status::kInvalidArgument);
    CHECK(canvas.empty());
    CHECK(letter::render_edges(grid, levels, ramp, 0.25F, false, canvas) == takt::Status::kInvalidArgument);
    CHECK(canvas.empty());
    letter::SampleGrid braille_grid{};
    REQUIRE(braille_grid.reset(2U, 4U) == takt::Status::kOk);
    const std::vector<std::uint8_t> braille_levels{0U, 2U, 0U, 0U, 0U, 0U, 0U, 0U};
    CHECK(letter::render_braille(braille_grid, braille_levels, canvas) == takt::Status::kInvalidArgument);
    CHECK(canvas.empty());
}

TEST_CASE(glyphs_canvas_too_wide) {
    letter::SampleGrid grid{};
    REQUIRE(grid.reset(1025U, 1U) == takt::Status::kOk);
    for (std::uint32_t x{0U}; x < 1025U; ++x) {
        grid.at(x, 0U) = visible_sample(0.0F, letter::Rgb{});
    }
    const std::vector<std::uint8_t> levels(1025U, 0U);
    const letter::Ramp ramp{};
    letter::Canvas canvas{};
    REQUIRE(canvas.reset(1U, 1U) == takt::Status::kOk);
    CHECK(letter::render_ramp(grid, levels, ramp, canvas) == takt::Status::kResourceLimit);
    CHECK(canvas.empty());
}
