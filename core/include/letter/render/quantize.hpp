/// @file quantize.hpp
/// @brief Quantisation of the luminance to a few levels (the glyphs of a ramp, or the on and off of a dot), with
/// or without dithering.

#ifndef LETTER_RENDER_QUANTIZE_HPP
#define LETTER_RENDER_QUANTIZE_HPP

#include <cstdint>
#include <vector>

#include "letter/process/sample_grid.hpp"
#include "takt/core/status.hpp"

namespace letter {

/// How the error of quantisation is spread.
enum class Dither : std::uint8_t {
    kNone,            ///< each sample to its nearest level
    kFloydSteinberg,  ///< error diffusion: 7/16 right, 3/16 below left, 5/16 below, 1/16 below right
    kAtkinson,        ///< error diffusion of 6/8 of the error: 1/8 to each of right, two right, below left,
                      ///< below, below right and two below
    kBayer4,          ///< ordered dithering with the 4 × 4 Bayer matrix
    kBayer8,          ///< ordered dithering with the 8 × 8 Bayer matrix
};

/// Quantises the luminance v of every sample of @p grid to one of L = @p level_count levels; level i stands for
/// the luminance i / (L − 1). Alpha is not looked at (the renderers blank the invisible samples). With
/// q(x) = clamp(floor(x × (L − 1) + 0.5), 0, L − 1):
/// - kNone: level = q(v).
/// - kFloydSteinberg, kAtkinson: the samples in raster order (rows from the top, each row from the left); with v'
///   = v plus the error passed to this sample, level = q(v'), and the error e = v' − level / (L − 1) is passed on
///   with the weights above (relative to the sample; x to the right, y downwards). Error for a position outside
///   the grid is dropped.
/// - kBayer4, kBayer8 (n = 4 or 8, M the n × n Bayer matrix with the values 0 to n² − 1):
///   level = clamp(floor(v × (L − 1) + (M[y mod n][x mod n] + 0.5) / n²), 0, L − 1).
///   M4's rows are {0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}. M8[y][x] = 4 × M4[y mod 4][x mod 4]
///   + B[y / 4][x / 4] with B = {{0, 2}, {3, 1}}; M8's first row is {0, 32, 8, 40, 2, 34, 10, 42}.
/// All arithmetic is in double: x = static_cast<double>(v) (a NaN luminance counts as 0), the errors passed on are
/// kept in a double buffer, level i stands for static_cast<double>(i) / (L − 1), and floor()'s result is
/// converted with takt::saturating_cast before the clamp. Every mode keeps a luminance that is exactly a level
/// (0 and 1 in particular) at that level.
/// @param[out] levels width × height levels, row by row from the top; empty on error.
/// @return kOk; kInvalidArgument if the grid is empty, level_count is below 2 or above 256, or dither is not an
///         enumerator.
[[nodiscard]] takt::Status quantize(const SampleGrid& grid, std::uint32_t level_count, Dither dither,
                                    std::vector<std::uint8_t>& levels) noexcept;

}  // namespace letter

#endif  // LETTER_RENDER_QUANTIZE_HPP
