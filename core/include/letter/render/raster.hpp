/// @file raster.hpp
/// @brief The art drawn as pixels: each cell becomes a small block of pixels showing its glyph, with the built-in
/// 5 × 7 font (text/banner.hpp) for ASCII and drawn shapes for blocks, shades and braille. For PNG export and for
/// a GUI's preview.

#ifndef LETTER_RENDER_RASTER_HPP
#define LETTER_RENDER_RASTER_HPP

#include <cstdint>

#include "letter/image/color.hpp"
#include "letter/image/image.hpp"
#include "letter/render/canvas.hpp"
#include "takt/core/status.hpp"

namespace letter {

/// The size of one cell in pixels at scale 1. Its width / height is 0.5, the default cell aspect of convert().
inline constexpr std::uint32_t kRasterCellWidth{6U};
inline constexpr std::uint32_t kRasterCellHeight{12U};

/// The largest scale of rasterize().
inline constexpr std::uint32_t kMaxRasterScale{8U};

/// How rasterize() draws.
struct RasterOptions final {
    std::uint32_t scale{1U};       ///< each pixel of a cell becomes scale × scale pixels: 1 to kMaxRasterScale
    bool color{true};              ///< the cells' colours; else ink on background everywhere
    Rgb ink{204U, 204U, 204U};     ///< the glyphs' colour without color (the grey of write_html())
    Rgb background{0U, 0U, 0U};    ///< behind the glyphs: everywhere without color, else where a cell has none
};

/// Draws @p canvas into @p image: columns × kRasterCellWidth × scale by rows × kRasterCellHeight × scale pixels,
/// every pixel opaque (alpha 255).
///
/// The cell at column c and row r covers the pixels from (c × 6 × scale, r × 12 × scale). Within it, the pixel
/// (x, y) at scale 1 (x from 0 to 5, y from 0 to 11) is "on" or "off" by the glyph, and at scale s it is the
/// s × s pixels from (x × s, y × s). An on pixel has the foreground colour, an off pixel the background colour:
/// - with options.color: foreground = the cell's foreground; background = the cell's background if
///   has_background, else options.background;
/// - without: foreground = options.ink, background = options.background.
///
/// Which pixels are on, by the glyph g:
/// - U+2588 '█': all. U+2580 '▀': y < 6. U+2584 '▄': y ≥ 6. U+258C '▌': x < 3. U+2590 '▐': x ≥ 3.
/// - U+2591 '░': x and y both even. U+2592 '▒': x + y even. U+2593 '▓': all except where x and y are both odd.
/// - U+2800 to U+28FF (braille): the bits of g − U+2800 are the dots: bit 0 dot (0, 0), bit 1 (0, 1), bit 2
///   (0, 2), bit 3 (1, 0), bit 4 (1, 1), bit 5 (1, 2), bit 6 (0, 3), bit 7 (1, 3), as (dot column, dot row).
///   Dot (i, j) is the 2 × 2 pixels x in {3i, 3i + 1}, y in {3j, 3j + 1}. U+2800 has none on.
/// - U+0020 to U+007E: the letter font_glyph(g), its 5 × 7 pixels at x 0–4 and y 2–8: (x, y) is on when
///   x < 5, 2 ≤ y ≤ 8 and bit (4 − x) of row (y − 2) is set. The space has none on.
/// - Any other value (another code point, a control character, a value that is not a scalar value): as '?'.
///
/// @param[out] image the picture; empty on error.
/// @return kOk; kInvalidArgument for an empty canvas, or a scale of 0 or above kMaxRasterScale;
///         check_image_size()'s status for the picture's size (kResourceLimit when too large), checked before
///         anything is allocated.
[[nodiscard]] takt::Status rasterize(const Canvas& canvas, const RasterOptions& options, Image& image) noexcept;

}  // namespace letter

#endif  // LETTER_RENDER_RASTER_HPP
