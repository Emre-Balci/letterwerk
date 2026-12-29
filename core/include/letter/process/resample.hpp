/// @file resample.hpp
/// @brief From a picture to a grid of samples: how many rows the art gets, and the averaging itself.

#ifndef LETTER_PROCESS_RESAMPLE_HPP
#define LETTER_PROCESS_RESAMPLE_HPP

#include <cstdint>

#include "letter/image/image.hpp"
#include "letter/process/sample_grid.hpp"
#include "takt/core/status.hpp"

namespace letter {

/// The usual width / height of a character cell: terminal fonts are about twice as tall as wide.
inline constexpr float kDefaultCellAspect{0.5F};

/// Chooses the number of rows of an art @p columns cells wide, so that the picture keeps its proportions when
/// each cell is @p cell_aspect times as wide as it is tall:
///     rows = round(columns × (image_height / image_width) × cell_aspect)
/// computed in double, where round is std::round (half away from zero) followed by
/// takt::saturating_cast<std::uint32_t> — not takt::saturating_round, which rounds half to even; then raised
/// to 1 and lowered to kMaxCanvasSide if needed. Examples: 200 × 100 pixels, 80 columns and 0.5 give 20 rows;
/// 100 × 100, 5 columns and 0.5 give 3 (2.5 rounds up).
/// @param[out] rows the result; unchanged on error.
/// @return kOk; kInvalidArgument if image_width or image_height is 0, columns is 0 or above kMaxCanvasSide, or
///         cell_aspect is not within [0.1, 10] (NaN included).
[[nodiscard]] takt::Status fit_rows(std::uint32_t image_width, std::uint32_t image_height, std::uint32_t columns,
                                    float cell_aspect, std::uint32_t& rows) noexcept;

/// Averages @p image over a grid of @p width × @p height samples with an area-weighted box filter.
///
/// Sample (sx, sy) covers the rectangle of the picture with x from x0 = (sx × W) / width to x1 = ((sx + 1) × W) /
/// width, and y from y0 = (sy × H) / height to y1 = ((sy + 1) × H) / height, W × H being the picture's size. Form
/// each product in integers (it is below 2^28, so exact), convert it to double, then divide; never multiply by a
/// precomputed W / width, whose rounding can push the last bound past W. The first bound is then exactly 0 and
/// the last exactly W. Pixel (px, py) is the unit square [px, px + 1) × [py, py + 1); the sample visits the pixels
/// px = floor(x0) … min(ceil(x1), W) − 1 and py = floor(y0) … min(ceil(y1), H) − 1, each with the weight
/// w = (the overlap of [px, px + 1) with [x0, x1)) × (the overlap of [py, py + 1) with [y0, y1)). With a = alpha /
/// 255 of each pixel, the sample gets:
/// - alpha = Σ w·a / Σ w;
/// - each colour channel c = Σ w·a·c / Σ w·a, the average of the visible colour, rounded with std::round (half
///   away from zero) and takt::saturating_cast<std::uint8_t>; black when Σ w·a is 0. Example: two opaque
///   pixels with channel values 0 and 1 averaged into one sample give 1 (0.5 rounds up);
/// - luminance = luma() of the three unrounded channel averages; 0 when Σ w·a is 0.
/// Sums are accumulated in double. The same rule shrinks and enlarges: a sample smaller than a pixel takes that
/// pixel's values, or a weighted mix where it straddles pixels. The work is about W × H + width × height.
/// @param[out] grid reset to width × height samples; empty on error.
/// @return kOk; kInvalidArgument if @p image is empty or width or height is 0; kResourceLimit if width or
///         height is above kMaxGridSide. These are checked in that order, as SampleGrid::reset() does.
[[nodiscard]] takt::Status resample(const Image& image, std::uint32_t width, std::uint32_t height,
                                    SampleGrid& grid) noexcept;

}  // namespace letter

#endif  // LETTER_PROCESS_RESAMPLE_HPP
