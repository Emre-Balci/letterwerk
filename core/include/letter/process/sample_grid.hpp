/// @file sample_grid.hpp
/// @brief A picture reduced to a grid of samples: per sample, its luminance, its coverage and its colour.

#ifndef LETTER_PROCESS_SAMPLE_GRID_HPP
#define LETTER_PROCESS_SAMPLE_GRID_HPP

#include <cstdint>
#include <vector>

#include "letter/image/color.hpp"
#include "takt/core/status.hpp"

namespace letter {

/// A sample whose alpha is below this is blank in the art (a space), whatever its luminance; adjust() leaves
/// such samples out of its statistics.
inline constexpr float kVisibleAlpha{0.5F};

/// One sample: the average of a picture over a rectangle of it (see resample()).
struct Sample final {
    float luminance{0.0F};  ///< in [0, 1]: luma() of the unrounded average colour (see resample()), then
                            ///< changed by adjust()
    float alpha{0.0F};      ///< in [0, 1]: the average alpha (coverage) of the rectangle
    Rgb color{};            ///< the average colour weighted by alpha; black where alpha is 0
};

/// width × height samples, row by row from the top. A new or reset grid holds Sample{} everywhere.
class SampleGrid final {
public:
    SampleGrid() noexcept = default;

    /// Makes the grid @p width × @p height samples, all Sample{}.
    /// @return kOk; kInvalidArgument if a side is 0; kResourceLimit if a side is above kMaxGridSide. On error the
    ///         grid is empty.
    [[nodiscard]] takt::Status reset(std::uint32_t width, std::uint32_t height) noexcept;

    /// Makes the grid empty (0 × 0).
    void clear() noexcept;

    [[nodiscard]] std::uint32_t width() const noexcept {
        return width_;
    }

    [[nodiscard]] std::uint32_t height() const noexcept {
        return height_;
    }

    [[nodiscard]] bool empty() const noexcept {
        return samples_.empty();
    }

    /// @pre x < width() and y < height()
    [[nodiscard]] const Sample& at(std::uint32_t x, std::uint32_t y) const noexcept;

    /// @pre x < width() and y < height()
    [[nodiscard]] Sample& at(std::uint32_t x, std::uint32_t y) noexcept;

private:
    std::uint32_t width_{0U};
    std::uint32_t height_{0U};
    std::vector<Sample> samples_{};
};

}  // namespace letter

#endif  // LETTER_PROCESS_SAMPLE_GRID_HPP
