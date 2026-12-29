/// @file raster.cpp
/// @brief The art drawn as pixels.

#include "letter/render/raster.hpp"

#include <cstdint>

#include "letter/text/banner.hpp"

namespace letter {

namespace {

/// @return true if bit @p index of @p bits is set.
[[nodiscard]] bool bit_is_set(const std::uint32_t bits, const std::uint32_t index) noexcept {
    return ((bits >> index) & 1U) != 0U;
}

/// @return true if the pixel (x, y) of the braille glyph with @p dots (its bits after U+2800) is on.
[[nodiscard]] bool braille_pixel_is_on(const std::uint32_t dots, const std::uint32_t x, const std::uint32_t y) noexcept {
    bool on{false};
    // Dot (i, j) covers x in {3 i, 3 i + 1} and y in {3 j, 3 j + 1}; the third column and row of a dot cell are gaps.
    if (((x % 3U) < 2U) && ((y % 3U) < 2U)) {
        const std::uint32_t dot_column{x / 3U};
        const std::uint32_t dot_row{y / 3U};
        std::uint32_t dot_index{0U};
        if (dot_row < 3U) {
            dot_index = (dot_column * 3U) + dot_row;
        } else {
            dot_index = 6U + dot_column;
        }
        on = bit_is_set(dots, dot_index);
    }
    return on;
}

/// @return true if the pixel (x, y) of the cell glyph @p glyph is on, for x from 0 to 5 and y from 0 to 11.
[[nodiscard]] bool glyph_pixel_is_on(const char32_t glyph, const std::uint32_t x, const std::uint32_t y) noexcept {
    bool on{false};
    if (glyph == U'\u2588') {  // '█'
        on = true;
    } else if (glyph == U'\u2580') {  // '▀'
        on = y < 6U;
    } else if (glyph == U'\u2584') {  // '▄'
        on = y >= 6U;
    } else if (glyph == U'\u258C') {  // '▌'
        on = x < 3U;
    } else if (glyph == U'\u2590') {  // '▐'
        on = x >= 3U;
    } else if (glyph == U'\u2591') {  // '░'
        on = ((x % 2U) == 0U) && ((y % 2U) == 0U);
    } else if (glyph == U'\u2592') {  // '▒'
        on = (((x + y) % 2U) == 0U);
    } else if (glyph == U'\u2593') {  // '▓'
        on = !(((x % 2U) == 1U) && ((y % 2U) == 1U));
    } else if ((glyph >= U'\u2800') && (glyph <= U'\u28FF')) {  // braille
        on = braille_pixel_is_on(static_cast<std::uint32_t>(glyph) - 0x2800U, x, y);
    } else {
        // Printable ASCII and, through font_glyph(), every other value as '?'.
        const GlyphRows rows{font_glyph(glyph)};
        if ((x < kFontWidth) && (y >= 2U) && (y < (2U + kFontHeight))) {
            on = bit_is_set(static_cast<std::uint32_t>(rows[y - 2U]), 4U - x);
        }
    }
    return on;
}

/// @return @p color with alpha 255.
[[nodiscard]] constexpr Rgba opaque(const Rgb color) noexcept {
    return Rgba{color.r, color.g, color.b, 255U};
}

/// Fills the square of @p scale x @p scale pixels at (@p left, @p top).
void fill_square(Image& image, const std::uint32_t left, const std::uint32_t top, const std::uint32_t scale,
                 const Rgba color) noexcept {
    for (std::uint32_t dy{0U}; dy < scale; ++dy) {
        for (std::uint32_t dx{0U}; dx < scale; ++dx) {
            image.set_pixel(left + dx, top + dy, color);
        }
    }
}

/// Draws @p cell with its top left corner at the pixel (@p left, @p top).
void draw_cell(Image& image, const Cell& cell, const RasterOptions& options, const std::uint32_t left,
               const std::uint32_t top) noexcept {
    Rgba foreground{opaque(options.ink)};
    Rgba background{opaque(options.background)};
    if (options.color) {
        foreground = opaque(cell.foreground);
        if (cell.has_background) {
            background = opaque(cell.background);
        }
    }
    for (std::uint32_t y{0U}; y < kRasterCellHeight; ++y) {
        for (std::uint32_t x{0U}; x < kRasterCellWidth; ++x) {
            const Rgba color{glyph_pixel_is_on(cell.glyph, x, y) ? foreground : background};
            fill_square(image, left + (x * options.scale), top + (y * options.scale), options.scale, color);
        }
    }
}

}  // namespace

takt::Status rasterize(const Canvas& canvas, const RasterOptions& options, Image& image) noexcept {
    image.clear();
    if (canvas.empty() || (options.scale == 0U) || (options.scale > kMaxRasterScale)) {
        return takt::Status::kInvalidArgument;
    }

    const std::uint32_t cell_width{kRasterCellWidth * options.scale};
    const std::uint32_t cell_height{kRasterCellHeight * options.scale};
    const std::uint64_t width{static_cast<std::uint64_t>(canvas.columns()) * cell_width};
    const std::uint64_t height{static_cast<std::uint64_t>(canvas.rows()) * cell_height};
    const takt::Status size_status{check_image_size(width, height)};
    if (!takt::is_ok(size_status)) {
        return size_status;
    }
    const takt::Status reset_status{
        image.reset(static_cast<std::uint32_t>(width), static_cast<std::uint32_t>(height), Rgba{0U, 0U, 0U, 255U})};
    if (!takt::is_ok(reset_status)) {
        return reset_status;
    }

    for (std::uint32_t row{0U}; row < canvas.rows(); ++row) {
        for (std::uint32_t column{0U}; column < canvas.columns(); ++column) {
            draw_cell(image, canvas.at(column, row), options, column * cell_width, row * cell_height);
        }
    }
    return takt::Status::kOk;
}

}  // namespace letter
