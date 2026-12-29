#include "letter/render/glyphs.hpp"

#include <cmath>
#include <cstddef>

namespace letter {
namespace {

constexpr double kSobelDivisor{4.0};

/// @return true if @p levels has @p expected_size entries and every entry is below @p limit.
[[nodiscard]] bool levels_are_below(const std::vector<std::uint8_t>& levels, const std::size_t expected_size,
                                    const std::size_t limit) noexcept {
    bool below{levels.size() == expected_size};
    for (std::size_t index{0U}; below && (index < levels.size()); ++index) {
        below = static_cast<std::size_t>(levels[index]) < limit;
    }
    return below;
}

[[nodiscard]] std::size_t sample_count(const SampleGrid& grid) noexcept {
    const std::size_t width{grid.width()};
    return width * grid.height();
}

[[nodiscard]] bool is_visible(const Sample& sample) noexcept {
    return !(sample.alpha < kVisibleAlpha);
}

[[nodiscard]] double luminance_at(const SampleGrid& grid, const std::uint32_t x, const std::uint32_t y) noexcept {
    return static_cast<double>(grid.at(x, y).luminance);
}

/// @return the neighbour before @p value, clamped at 0 (never subtracts 1 from an unsigned 0).
[[nodiscard]] std::uint32_t previous_neighbour(const std::uint32_t value) noexcept {
    return (value == 0U) ? 0U : (value - 1U);
}

/// @return the neighbour after @p value, clamped at @p last (never adds past it).
[[nodiscard]] std::uint32_t next_neighbour(const std::uint32_t value, const std::uint32_t last) noexcept {
    return (value == last) ? value : (value + 1U);
}

/// @return the edge glyph of a gradient (gx, gy), binned at 22.5°, 67.5°, 112.5° and 157.5°.
[[nodiscard]] char32_t edge_glyph(const double gx, const double gy) noexcept {
    const double ax{std::fabs(gx)};
    const double ay{std::fabs(gy)};
    char32_t glyph{};
    if (ay < (kTan22Point5 * ax)) {
        glyph = kGlyphVertical;
    } else if (ax <= (kTan22Point5 * ay)) {
        glyph = kGlyphHorizontal;
    } else if ((gx > 0.0) == (gy > 0.0)) {
        glyph = kGlyphRising;
    } else {
        glyph = kGlyphFalling;
    }
    return glyph;
}

/// @return (sum + count / 2) / count for a mean over @p count values, in integers.
[[nodiscard]] std::uint8_t mean_channel(const std::uint32_t sum, const std::uint32_t count) noexcept {
    return static_cast<std::uint8_t>((sum + (count / 2U)) / count);
}

/// @return the dot bit of braille position (@p dx, @p dy), with dx in {0, 1} and dy in {0, 1, 2, 3}.
[[nodiscard]] constexpr std::uint32_t braille_dot_bit(const std::uint32_t dx, const std::uint32_t dy) noexcept {
    return (dy < 3U) ? (1U << ((3U * dx) + dy)) : (1U << (6U + dx));
}

/// The blocks mode in two colours: each half of the cell shows the colour of its sample, if that is visible.
void set_colored_block(Cell& cell, const Sample& upper, const Sample& lower) noexcept {
    const bool upper_visible{is_visible(upper)};
    const bool lower_visible{is_visible(lower)};
    if (upper_visible && lower_visible) {
        cell.glyph = kGlyphUpperHalf;
        cell.foreground = upper.color;
        cell.background = lower.color;
        cell.has_background = true;
    } else if (upper_visible) {
        cell.glyph = kGlyphUpperHalf;
        cell.foreground = upper.color;
    } else if (lower_visible) {
        cell.glyph = kGlyphLowerHalf;
        cell.foreground = lower.color;
    }
}

/// The blocks mode with one colour per cell: each half is on or off, and two that are on share their mean colour.
void set_plain_block(Cell& cell, const Sample& upper, const bool upper_on, const Sample& lower,
                     const bool lower_on) noexcept {
    if (upper_on && lower_on) {
        cell.glyph = kGlyphFullBlock;
        cell.foreground = Rgb{mean_channel(static_cast<std::uint32_t>(upper.color.r) + lower.color.r, 2U),
                              mean_channel(static_cast<std::uint32_t>(upper.color.g) + lower.color.g, 2U),
                              mean_channel(static_cast<std::uint32_t>(upper.color.b) + lower.color.b, 2U)};
    } else if (upper_on) {
        cell.glyph = kGlyphUpperHalf;
        cell.foreground = upper.color;
    } else if (lower_on) {
        cell.glyph = kGlyphLowerHalf;
        cell.foreground = lower.color;
    }
}

/// The braille mode: the 2 x 4 samples from (@p left, @p top) become the dots of @p cell, in their mean colour.
void set_braille(Cell& cell, const SampleGrid& grid, const std::vector<std::uint8_t>& levels, const std::uint32_t left,
                 const std::uint32_t top) noexcept {
    std::uint32_t bits{0U};
    std::uint32_t red_sum{0U};
    std::uint32_t green_sum{0U};
    std::uint32_t blue_sum{0U};
    std::uint32_t count{0U};
    for (std::uint32_t dy{0U}; dy < 4U; ++dy) {
        for (std::uint32_t dx{0U}; dx < 2U; ++dx) {
            const std::uint32_t sample_x{left + dx};
            const std::uint32_t sample_y{top + dy};
            const Sample& sample{grid.at(sample_x, sample_y)};
            const std::size_t index{(static_cast<std::size_t>(sample_y) * grid.width()) + sample_x};
            if (is_visible(sample) && (levels[index] == 1U)) {
                bits |= braille_dot_bit(dx, dy);
                red_sum += static_cast<std::uint32_t>(sample.color.r);
                green_sum += static_cast<std::uint32_t>(sample.color.g);
                blue_sum += static_cast<std::uint32_t>(sample.color.b);
                ++count;
            }
        }
    }
    if (bits != 0U) {
        cell.glyph = static_cast<char32_t>(kGlyphBrailleBase + bits);
        cell.foreground =
            Rgb{mean_channel(red_sum, count), mean_channel(green_sum, count), mean_channel(blue_sum, count)};
    }
}

}  // namespace

takt::Status render_ramp(const SampleGrid& grid, const std::vector<std::uint8_t>& levels, const Ramp& ramp,
                           Canvas& canvas) noexcept {
    if (grid.empty() || !levels_are_below(levels, sample_count(grid), ramp.size())) {
        canvas.clear();
        return takt::Status::kInvalidArgument;
    }
    const takt::Status status{canvas.reset(grid.width(), grid.height())};
    if (!takt::is_ok(status)) {
        return status;
    }
    for (std::uint32_t y{0U}; y < grid.height(); ++y) {
        for (std::uint32_t x{0U}; x < grid.width(); ++x) {
            const Sample& sample{grid.at(x, y)};
            if (!is_visible(sample)) {
                continue;
            }
            const std::size_t index{(static_cast<std::size_t>(y) * grid.width()) + x};
            Cell& cell{canvas.at(x, y)};
            cell.glyph = ramp.glyph(levels[index]);
            cell.foreground = sample.color;
        }
    }
    return takt::Status::kOk;
}

takt::Status render_edges(const SampleGrid& grid, const std::vector<std::uint8_t>& levels, const Ramp& ramp,
                            const float threshold, const bool fill, Canvas& canvas) noexcept {
    const bool threshold_valid{(threshold > 0.0F) && (threshold <= 1.5F)};
    if (grid.empty() || !levels_are_below(levels, sample_count(grid), ramp.size()) || !threshold_valid) {
        canvas.clear();
        return takt::Status::kInvalidArgument;
    }
    const takt::Status status{canvas.reset(grid.width(), grid.height())};
    if (!takt::is_ok(status)) {
        return status;
    }
    const double threshold_value{static_cast<double>(threshold)};
    for (std::uint32_t y{0U}; y < grid.height(); ++y) {
        for (std::uint32_t x{0U}; x < grid.width(); ++x) {
            const Sample& sample{grid.at(x, y)};
            if (!is_visible(sample)) {
                continue;
            }
            const std::uint32_t left{previous_neighbour(x)};
            const std::uint32_t right{next_neighbour(x, grid.width() - 1U)};
            const std::uint32_t up{previous_neighbour(y)};
            const std::uint32_t down{next_neighbour(y, grid.height() - 1U)};
            const double left_up{luminance_at(grid, left, up)};
            const double left_middle{luminance_at(grid, left, y)};
            const double left_down{luminance_at(grid, left, down)};
            const double middle_up{luminance_at(grid, x, up)};
            const double middle_down{luminance_at(grid, x, down)};
            const double right_up{luminance_at(grid, right, up)};
            const double right_middle{luminance_at(grid, right, y)};
            const double right_down{luminance_at(grid, right, down)};
            const double gx{(right_up + (2.0 * right_middle) + right_down) -
                            (left_up + (2.0 * left_middle) + left_down)};
            const double gy{(left_down + (2.0 * middle_down) + right_down) -
                            (left_up + (2.0 * middle_up) + right_up)};
            const double magnitude{std::sqrt((gx * gx) + (gy * gy)) / kSobelDivisor};
            Cell& cell{canvas.at(x, y)};
            if (magnitude >= threshold_value) {
                cell.glyph = edge_glyph(gx, gy);
                cell.foreground = sample.color;
            } else if (fill) {
                const std::size_t index{(static_cast<std::size_t>(y) * grid.width()) + x};
                cell.glyph = ramp.glyph(levels[index]);
                cell.foreground = sample.color;
            }
        }
    }
    return takt::Status::kOk;
}

takt::Status render_blocks(const SampleGrid& grid, const std::vector<std::uint8_t>& levels, const bool colored,
                             Canvas& canvas) noexcept {
    bool valid{!grid.empty() && ((grid.height() % 2U) == 0U)};
    if (valid && !colored) {
        valid = levels_are_below(levels, sample_count(grid), 2U);
    }
    if (!valid) {
        canvas.clear();
        return takt::Status::kInvalidArgument;
    }
    const takt::Status status{canvas.reset(grid.width(), grid.height() / 2U)};
    if (!takt::is_ok(status)) {
        return status;
    }
    for (std::uint32_t y{0U}; y < canvas.rows(); ++y) {
        for (std::uint32_t x{0U}; x < canvas.columns(); ++x) {
            const std::uint32_t upper_y{2U * y};
            const std::uint32_t lower_y{upper_y + 1U};
            const Sample& upper{grid.at(x, upper_y)};
            const Sample& lower{grid.at(x, lower_y)};
            Cell& cell{canvas.at(x, y)};
            if (colored) {
                set_colored_block(cell, upper, lower);
            } else {
                const std::size_t upper_index{(static_cast<std::size_t>(upper_y) * grid.width()) + x};
                const std::size_t lower_index{(static_cast<std::size_t>(lower_y) * grid.width()) + x};
                const bool upper_on{is_visible(upper) && (levels[upper_index] == 1U)};
                const bool lower_on{is_visible(lower) && (levels[lower_index] == 1U)};
                set_plain_block(cell, upper, upper_on, lower, lower_on);
            }
        }
    }
    return takt::Status::kOk;
}

takt::Status render_braille(const SampleGrid& grid, const std::vector<std::uint8_t>& levels,
                              Canvas& canvas) noexcept {
    const bool shape_valid{!grid.empty() && ((grid.width() % 2U) == 0U) && ((grid.height() % 4U) == 0U)};
    if (!shape_valid || !levels_are_below(levels, sample_count(grid), 2U)) {
        canvas.clear();
        return takt::Status::kInvalidArgument;
    }
    const takt::Status status{canvas.reset(grid.width() / 2U, grid.height() / 4U)};
    if (!takt::is_ok(status)) {
        return status;
    }
    for (std::uint32_t y{0U}; y < canvas.rows(); ++y) {
        for (std::uint32_t x{0U}; x < canvas.columns(); ++x) {
            set_braille(canvas.at(x, y), grid, levels, 2U * x, 4U * y);
        }
    }
    return takt::Status::kOk;
}

}  // namespace letter
