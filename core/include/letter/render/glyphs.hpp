/// @file glyphs.hpp
/// @brief The glyph modes: how quantised samples become the cells of the art.
///
/// Every function here first checks all of its arguments, levels included (kInvalidArgument): every level is
/// checked, also those of invisible samples, and in render_edges() also when fill is false. Then it resets
/// @p canvas to its own size and returns Canvas::reset()'s status if that fails (kResourceLimit when a side would
/// be above kMaxCanvasSide: a grid may be up to kMaxGridSide wide). Then it fills the cells. On error @p canvas is
/// empty. A cell made from an invisible sample (alpha below kVisibleAlpha) is Cell{}: a space, black, no
/// background.

#ifndef LETTER_RENDER_GLYPHS_HPP
#define LETTER_RENDER_GLYPHS_HPP

#include <cstdint>
#include <vector>

#include "letter/process/sample_grid.hpp"
#include "letter/render/canvas.hpp"
#include "letter/render/ramp.hpp"
#include "takt/core/status.hpp"

namespace letter {

/// Glyphs of the edge mode.
inline constexpr char32_t kGlyphVertical{U'|'};
inline constexpr char32_t kGlyphRising{U'/'};
inline constexpr char32_t kGlyphHorizontal{U'-'};
inline constexpr char32_t kGlyphFalling{U'\\'};

/// tan(22.5°): the edge mode's boundary between a straight and a diagonal direction.
inline constexpr double kTan22Point5{0.41421356237309503};

/// Glyphs of the half-block mode: upper half block, lower half block, full block.
inline constexpr char32_t kGlyphUpperHalf{0x2580U};
inline constexpr char32_t kGlyphLowerHalf{0x2584U};
inline constexpr char32_t kGlyphFullBlock{0x2588U};

/// The braille pattern without dots; a cell with dots gets this plus its dot bits (see render_braille()).
inline constexpr char32_t kGlyphBrailleBase{0x2800U};

/// Ramp mode, one sample per cell. The canvas is grid.width() × grid.height(); cell (x, y) gets the glyph
/// ramp.glyph(levels[y × width + x]) and the sample's colour as foreground, no background. An invisible sample
/// gives Cell{}.
/// @param levels quantize(grid, ramp.size(), …)'s output.
/// @return kOk; kInvalidArgument if the grid is empty, levels.size() is not width × height, or a level is at or
///         above ramp.size(); then Canvas::reset()'s status.
[[nodiscard]] takt::Status render_ramp(const SampleGrid& grid, const std::vector<std::uint8_t>& levels,
                                       const Ramp& ramp, Canvas& canvas) noexcept;

/// Edge mode, one sample per cell: where the luminance changes sharply, a line glyph that follows the edge;
/// elsewhere the cell of render_ramp() if @p fill, or Cell{} if not.
///
/// The Sobel gradient at (x, y), x to the right and y downwards, with p(i, j) the luminance of sample (i, j) and
/// the neighbours clamped to the grid (the column left of x is x − 1, or x itself when x is 0; the one right of x
/// is x + 1, or x when x is width − 1; rows likewise; never subtract 1 from an unsigned 0 before clamping):
///     gx = [p(x+1, y−1) + 2 p(x+1, y) + p(x+1, y+1)] − [p(x−1, y−1) + 2 p(x−1, y) + p(x−1, y+1)]
///     gy = [p(x−1, y+1) + 2 p(x, y+1) + p(x+1, y+1)] − [p(x−1, y−1) + 2 p(x, y−1) + p(x+1, y−1)]
///     magnitude = sqrt(gx² + gy²) / 4 (1 for a straight step from 0 to 1)
/// computed in double. A visible sample whose magnitude is at least @p threshold gets an edge glyph, with
/// ax = |gx|, ay = |gy| and t = kTan22Point5: ay < t × ax → '|'; otherwise ax ≤ t × ay → '-'; otherwise gx and gy of
/// the same sign → '/', of opposite signs → '\'. Its foreground is the sample's colour. (This is the gradient's
/// angle atan2(gy, gx) binned at 22.5°, 67.5°, 112.5° and 157.5°, without atan2 or π.) Examples, at the centre of
/// a 5 × 5 grid: luminance 0 in columns 0–1 and 1 in columns 2–4 (a vertical edge) → gx > 0, gy = 0 → '|';
/// luminance (x + y) / 8 (dark top left, bright bottom right) → gx = gy = 1 → '/'; luminance (4 − x + y) / 8
/// (dark top right, bright bottom left) → gx = −1, gy = 1 → '\'.
/// @return kOk; kInvalidArgument as render_ramp(), or if threshold is not within (0, 1.5] (NaN included); then
///         Canvas::reset()'s status.
[[nodiscard]] takt::Status render_edges(const SampleGrid& grid, const std::vector<std::uint8_t>& levels,
                                        const Ramp& ramp, float threshold, bool fill, Canvas& canvas) noexcept;

/// Half-block mode, two samples per cell, one above the other. The canvas is grid.width() × (grid.height() / 2);
/// cell (x, y) is made of the upper sample (x, 2y) and the lower sample (x, 2y + 1).
/// - @p colored: both visible → '▀' with foreground = the upper colour and background = the lower colour
///   (has_background); only the upper visible → '▀', foreground = the upper colour; only the lower → '▄',
///   foreground = the lower colour; neither → Cell{}. @p levels is not read (it may be empty).
/// - not @p colored: a half is on when its sample is visible and its level is 1. Neither on → Cell{}; the upper
///   only → '▀'; the lower only → '▄'; both → '█'. The foreground is the colour of the half that is on, or, for
///   both, per channel (upper + lower + 1) / 2 in integers; no background.
/// @param levels quantize(grid, 2, …)'s output, when not @p colored.
/// @return kOk; kInvalidArgument if the grid is empty or its height is odd, or, when not @p colored,
///         levels.size() is not width × height or a level is above 1; then Canvas::reset()'s status.
[[nodiscard]] takt::Status render_blocks(const SampleGrid& grid, const std::vector<std::uint8_t>& levels, bool colored,
                                         Canvas& canvas) noexcept;

/// Braille mode, 2 × 4 samples per cell. The canvas is (grid.width() / 2) × (grid.height() / 4); cell (x, y) has
/// a dot for each sample (2x + dx, 4y + dy), dx in {0, 1} and dy in {0, 1, 2, 3}. A dot is on when its sample is
/// visible and its level is 1. The dot bits, by (dx, dy): (0, 0) 0x01, (0, 1) 0x02, (0, 2) 0x04, (1, 0) 0x08,
/// (1, 1) 0x10, (1, 2) 0x20, (0, 3) 0x40, (1, 3) 0x80. A cell with dots on gets the glyph kGlyphBrailleBase + its
/// bits and, as foreground, per channel the mean of the colours of its dots that are on, (sum + count / 2) /
/// count in integers; a cell without dots on is Cell{} (a space, not U+2800).
/// @param levels quantize(grid, 2, …)'s output.
/// @return kOk; kInvalidArgument if the grid is empty, its width is odd or its height not a multiple of 4,
///         levels.size() is not width × height, or a level is above 1; then Canvas::reset()'s status.
[[nodiscard]] takt::Status render_braille(const SampleGrid& grid, const std::vector<std::uint8_t>& levels,
                                          Canvas& canvas) noexcept;

}  // namespace letter

#endif  // LETTER_RENDER_GLYPHS_HPP
