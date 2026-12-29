#include "letter/render/quantize.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "takt/numeric/float.hpp"

namespace letter {

namespace {

constexpr std::array<std::array<std::uint8_t, 4U>, 4U> kM4{{
    {{0U, 8U, 2U, 10U}},
    {{12U, 4U, 14U, 6U}},
    {{3U, 11U, 1U, 9U}},
    {{15U, 7U, 13U, 5U}},
}};

constexpr std::array<std::array<std::uint8_t, 8U>, 8U> kM8{{
    {{0U, 32U, 8U, 40U, 2U, 34U, 10U, 42U}},
    {{48U, 16U, 56U, 24U, 50U, 18U, 58U, 26U}},
    {{12U, 44U, 4U, 36U, 14U, 46U, 6U, 38U}},
    {{60U, 28U, 52U, 20U, 62U, 30U, 54U, 22U}},
    {{3U, 35U, 11U, 43U, 1U, 33U, 9U, 41U}},
    {{51U, 19U, 59U, 27U, 49U, 17U, 57U, 25U}},
    {{15U, 47U, 7U, 39U, 13U, 45U, 5U, 37U}},
    {{63U, 31U, 55U, 23U, 61U, 29U, 53U, 21U}},
}};

[[nodiscard]] std::int64_t clamp_level(const std::int64_t value, const std::int64_t last) noexcept {
    std::int64_t level{value};
    if (level < 0) {
        level = 0;
    } else if (level > last) {
        level = last;
    }
    return level;
}

[[nodiscard]] double luminance_of(const Sample& sample) noexcept {
    const double value{static_cast<double>(sample.luminance)};
    return std::isnan(value) ? 0.0 : value;
}

[[nodiscard]] std::int64_t nearest_level(const double value, const std::int64_t last) noexcept {
    const double scaled{(value * static_cast<double>(last)) + 0.5};
    return clamp_level(takt::saturating_cast<std::int64_t>(std::floor(scaled)), last);
}

void quantize_nearest(const SampleGrid& grid, const std::int64_t last,
                      std::vector<std::uint8_t>& levels) noexcept {
    const std::size_t width{grid.width()};
    const std::size_t height{grid.height()};
    levels.resize(width * height);
    for (std::size_t y{0U}; y < height; ++y) {
        for (std::size_t x{0U}; x < width; ++x) {
            const std::size_t index{(y * width) + x};
            const Sample& sample{grid.at(static_cast<std::uint32_t>(x), static_cast<std::uint32_t>(y))};
            levels[index] = static_cast<std::uint8_t>(nearest_level(luminance_of(sample), last));
        }
    }
}

template <std::size_t N>
void quantize_bayer(const SampleGrid& grid, const std::int64_t last,
                    const std::array<std::array<std::uint8_t, N>, N>& matrix,
                    std::vector<std::uint8_t>& levels) noexcept {
    constexpr double kCells{static_cast<double>(N * N)};
    const std::size_t width{grid.width()};
    const std::size_t height{grid.height()};
    levels.resize(width * height);
    for (std::size_t y{0U}; y < height; ++y) {
        const std::array<std::uint8_t, N>& row{matrix[y % N]};
        for (std::size_t x{0U}; x < width; ++x) {
            const std::size_t index{(y * width) + x};
            const Sample& sample{grid.at(static_cast<std::uint32_t>(x), static_cast<std::uint32_t>(y))};
            const double offset{(static_cast<double>(row[x % N]) + 0.5) / kCells};
            const double scaled{(luminance_of(sample) * static_cast<double>(last)) + offset};
            levels[index] = static_cast<std::uint8_t>(
                clamp_level(takt::saturating_cast<std::int64_t>(std::floor(scaled)), last));
        }
    }
}

/// The error that the rows still to come receive: the current row, the one below it and the one below that.
struct ErrorRows final {
    std::vector<double> current;
    std::vector<double> below;
    std::vector<double> below_two;
};

/// Atkinson: an eighth of @p error to each of six neighbours; the rest is dropped.
void spread_atkinson(ErrorRows& rows, const std::size_t x, const std::size_t rows_below, const double error) noexcept {
    const std::size_t width{rows.current.size()};
    if ((x + 1U) < width) {
        rows.current[x + 1U] += error / 8.0;
    }
    if ((x + 2U) < width) {
        rows.current[x + 2U] += error / 8.0;
    }
    if (rows_below >= 1U) {
        if (x > 0U) {
            rows.below[x - 1U] += error / 8.0;
        }
        rows.below[x] += error / 8.0;
        if ((x + 1U) < width) {
            rows.below[x + 1U] += error / 8.0;
        }
    }
    if (rows_below >= 2U) {
        rows.below_two[x] += error / 8.0;
    }
}

/// Floyd-Steinberg: 7, 3, 5 and 1 sixteenths of @p error to four neighbours.
void spread_floyd_steinberg(ErrorRows& rows, const std::size_t x, const std::size_t rows_below,
                            const double error) noexcept {
    const std::size_t width{rows.current.size()};
    if ((x + 1U) < width) {
        rows.current[x + 1U] += (error * 7.0) / 16.0;
    }
    if (rows_below >= 1U) {
        if (x > 0U) {
            rows.below[x - 1U] += (error * 3.0) / 16.0;
        }
        rows.below[x] += (error * 5.0) / 16.0;
        if ((x + 1U) < width) {
            rows.below[x + 1U] += error / 16.0;
        }
    }
}

void quantize_error_diffusion(const SampleGrid& grid, const std::int64_t last, const Dither dither,
                              std::vector<std::uint8_t>& levels) noexcept {
    const bool atkinson{dither == Dither::kAtkinson};
    const std::size_t width{grid.width()};
    const std::size_t height{grid.height()};
    levels.resize(width * height);
    ErrorRows rows{std::vector<double>(width, 0.0), std::vector<double>(width, 0.0), std::vector<double>(width, 0.0)};
    for (std::size_t y{0U}; y < height; ++y) {
        const std::size_t rows_below{height - y - 1U};
        for (std::size_t x{0U}; x < width; ++x) {
            const std::size_t index{(y * width) + x};
            const Sample& sample{grid.at(static_cast<std::uint32_t>(x), static_cast<std::uint32_t>(y))};
            const double value{luminance_of(sample) + rows.current[x]};
            const std::int64_t level{nearest_level(value, last)};
            levels[index] = static_cast<std::uint8_t>(level);
            const double error{value - (static_cast<double>(level) / static_cast<double>(last))};
            if (atkinson) {
                spread_atkinson(rows, x, rows_below, error);
            } else {
                spread_floyd_steinberg(rows, x, rows_below, error);
            }
        }
        if (rows_below >= 1U) {
            rows.current = std::move(rows.below);
            rows.below = std::move(rows.below_two);
            rows.below_two.assign(width, 0.0);
        }
    }
}

}  // namespace

takt::Status quantize(const SampleGrid& grid, const std::uint32_t level_count, const Dither dither,
                        std::vector<std::uint8_t>& levels) noexcept {
    levels.clear();
    const bool valid_dither{static_cast<std::uint8_t>(dither) <= static_cast<std::uint8_t>(Dither::kBayer8)};
    if (grid.empty() || (level_count < 2U) || (level_count > 256U) || !valid_dither) {
        return takt::Status::kInvalidArgument;
    }
    const std::int64_t last{static_cast<std::int64_t>(level_count) - 1};
    switch (dither) {
        case Dither::kNone:
            quantize_nearest(grid, last, levels);
            break;
        case Dither::kFloydSteinberg:
        case Dither::kAtkinson:
            quantize_error_diffusion(grid, last, dither, levels);
            break;
        case Dither::kBayer4:
            quantize_bayer<4U>(grid, last, kM4, levels);
            break;
        case Dither::kBayer8:
            quantize_bayer<8U>(grid, last, kM8, levels);
            break;
    }
    return takt::Status::kOk;
}

}  // namespace letter
