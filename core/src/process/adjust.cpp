// The adjustments of the luminance, as letter/process/adjust.hpp specifies.
#include "letter/process/adjust.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "takt/numeric/float.hpp"

namespace letter {
namespace {

constexpr std::size_t kBinCount{256U};
constexpr double kMinimumStretchRange{1.0 / 255.0};

/// Step 0: a NaN becomes 0, then the value is clamped to [0, 1].
[[nodiscard]] double clamp_unit(const double value) noexcept {
    double result{value};
    if (std::isnan(result)) {
        result = 0.0;
    } else if (result < 0.0) {
        result = 0.0;
    } else if (result > 1.0) {
        result = 1.0;
    }
    return result;
}

/// bin(v) = min(255, floor(v × 256)) for a v already clamped to [0, 1].
[[nodiscard]] std::size_t bin_of(const double luminance) noexcept {
    const double scaled{std::floor(luminance * static_cast<double>(kBinCount))};
    const std::size_t bin{takt::saturating_cast<std::size_t>(scaled)};
    return (bin < kBinCount) ? bin : (kBinCount - 1U);
}

/// kStretch: the 1st and the 99th percentile of the visible luminances become 0 and 1.
void apply_stretch(const SampleGrid& grid, std::vector<double>& luminances) noexcept {
    const std::size_t width{grid.width()};
    std::vector<double> visible{};
    visible.reserve(luminances.size());
    for (std::size_t y{0U}; y < std::size_t{grid.height()}; ++y) {
        for (std::size_t x{0U}; x < width; ++x) {
            if (grid.at(static_cast<std::uint32_t>(x), static_cast<std::uint32_t>(y)).alpha >= kVisibleAlpha) {
                visible.push_back(luminances[(y * width) + x]);
            }
        }
    }
    if (visible.empty()) {
        return;
    }
    const std::size_t last{visible.size() - 1U};
    const std::size_t low_index{last / 100U};
    const std::size_t high_index{last - low_index};
    // Only these two values of the sorted order are needed: std::sort would order the rest too, and is recursive.
    const auto low_position = visible.begin() + static_cast<std::ptrdiff_t>(low_index);
    std::nth_element(visible.begin(), low_position, visible.end());
    const double low{*low_position};
    const auto high_position = visible.begin() + static_cast<std::ptrdiff_t>(high_index);
    std::nth_element(low_position, high_position, visible.end());
    const double high{*high_position};
    const double range{high - low};
    if (range < kMinimumStretchRange) {
        return;
    }
    for (double& luminance : luminances) {
        luminance = (luminance - low) / range;
    }
}

/// kEqualize: histogram equalisation over 256 bins, with the counts combined in double.
void apply_equalize(const SampleGrid& grid, std::vector<double>& luminances) noexcept {
    const std::size_t width{grid.width()};
    std::array<std::uint32_t, kBinCount> histogram{};
    std::uint32_t visible_count{0U};
    for (std::size_t y{0U}; y < std::size_t{grid.height()}; ++y) {
        for (std::size_t x{0U}; x < width; ++x) {
            if (grid.at(static_cast<std::uint32_t>(x), static_cast<std::uint32_t>(y)).alpha >= kVisibleAlpha) {
                ++histogram[bin_of(luminances[(y * width) + x])];
                ++visible_count;
            }
        }
    }
    if (visible_count == 0U) {
        return;
    }
    std::array<std::uint32_t, kBinCount> cdf{};
    std::uint32_t running{0U};
    std::size_t lowest_bin{0U};
    bool lowest_found{false};
    for (std::size_t bin{0U}; bin < kBinCount; ++bin) {
        running += histogram[bin];
        cdf[bin] = running;
        if (!lowest_found && (histogram[bin] != 0U)) {
            lowest_bin = bin;
            lowest_found = true;
        }
    }
    const std::uint32_t count_at_lowest{cdf[lowest_bin]};
    if (count_at_lowest >= visible_count) {
        return;
    }
    const double offset{static_cast<double>(count_at_lowest)};
    const double span{static_cast<double>(visible_count) - offset};
    for (double& luminance : luminances) {
        const double from_counts{static_cast<double>(cdf[bin_of(luminance)]) - offset};
        luminance = from_counts / span;
    }
}

}  // namespace

takt::Status adjust(SampleGrid& grid, const Adjustments& adjustments) noexcept {
    const bool valid{(!grid.empty()) &&
                     (static_cast<std::uint8_t>(adjustments.levels) <= static_cast<std::uint8_t>(Levels::kEqualize)) &&
                     std::isfinite(adjustments.contrast) && (adjustments.contrast >= 0.0F) &&
                     (adjustments.contrast <= 10.0F) && std::isfinite(adjustments.brightness) &&
                     (adjustments.brightness >= -1.0F) && (adjustments.brightness <= 1.0F) &&
                     std::isfinite(adjustments.gamma) && (adjustments.gamma >= 0.1F) && (adjustments.gamma <= 10.0F)};
    if (!valid) {
        return takt::Status::kInvalidArgument;
    }

    const std::size_t width{grid.width()};
    const std::size_t height{grid.height()};
    std::vector<double> luminances(width * height, 0.0);
    for (std::size_t y{0U}; y < height; ++y) {
        for (std::size_t x{0U}; x < width; ++x) {
            const double luminance{static_cast<double>(
                grid.at(static_cast<std::uint32_t>(x), static_cast<std::uint32_t>(y)).luminance)};
            luminances[(y * width) + x] = clamp_unit(luminance);
        }
    }

    switch (adjustments.levels) {
        case Levels::kKeep:
            break;
        case Levels::kStretch:
            apply_stretch(grid, luminances);
            break;
        case Levels::kEqualize:
            apply_equalize(grid, luminances);
            break;
    }

    const double contrast{static_cast<double>(adjustments.contrast)};
    const double brightness{static_cast<double>(adjustments.brightness)};
    const double gamma_exponent{1.0 / static_cast<double>(adjustments.gamma)};
    for (std::size_t y{0U}; y < height; ++y) {
        for (std::size_t x{0U}; x < width; ++x) {
            double& luminance{luminances[(y * width) + x]};
            luminance = ((luminance - 0.5) * contrast) + 0.5;
            luminance = clamp_unit(luminance + brightness);
            if (luminance > 0.0) {
                luminance = std::pow(luminance, gamma_exponent);
            }
            if (adjustments.invert) {
                luminance = 1.0 - luminance;
            }
            grid.at(static_cast<std::uint32_t>(x), static_cast<std::uint32_t>(y)).luminance =
                static_cast<float>(luminance);
        }
    }
    return takt::Status::kOk;
}

}  // namespace letter
