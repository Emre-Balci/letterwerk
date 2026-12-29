#include "letter/process/resample.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "letter/image/color.hpp"
#include "letter/limits.hpp"
#include "takt/numeric/float.hpp"

namespace letter {

namespace {

/// One axis of a sample's rectangle: [start, end) in pixels, and the pixels it touches, [first, limit).
struct Bound final {
    double start{0.0};
    double end{0.0};
    std::uint32_t first{0U};
    std::uint32_t limit{0U};
};

/// The bound of sample @p index on an axis of @p samples samples covering @p side pixels. The products are made
/// in integers (below 2^28, so exact), then converted to double, so the first bound is exactly 0 and the last
/// exactly @p side.
[[nodiscard]] Bound sample_bound(const std::uint32_t index, const std::uint32_t samples,
                                 const std::uint32_t side) noexcept {
    const double count{static_cast<double>(samples)};
    const double start{static_cast<double>(static_cast<std::uint64_t>(index) * side) / count};
    const double end{static_cast<double>(static_cast<std::uint64_t>(index + 1U) * side) / count};
    const std::uint32_t first{takt::saturating_cast<std::uint32_t>(std::floor(start))};
    const std::uint32_t limit{std::min(takt::saturating_cast<std::uint32_t>(std::ceil(end)), side)};
    return Bound{start, end, first, limit};
}

/// The overlap of [@p start, @p end) with pixel @p pixel's unit square [pixel, pixel + 1).
[[nodiscard]] double overlap(const double start, const double end, const std::uint32_t pixel) noexcept {
    const double pixel_start{static_cast<double>(pixel)};
    return std::min(end, pixel_start + 1.0) - std::max(start, pixel_start);
}

/// Averages @p image over sample (@p sx, @p sy) of a @p width × @p height grid, with the pixels the sample
/// touches only.
void resample_sample(const Image& image, const std::uint32_t sx, const std::uint32_t sy, const std::uint32_t width,
                     const std::uint32_t height, Sample& sample) noexcept {
    const Bound x{sample_bound(sx, width, image.width())};
    const Bound y{sample_bound(sy, height, image.height())};
    double total{0.0};
    double visible{0.0};
    double red{0.0};
    double green{0.0};
    double blue{0.0};
    for (std::uint32_t py{y.first}; py < y.limit; ++py) {
        const double weight_y{overlap(y.start, y.end, py)};
        for (std::uint32_t px{x.first}; px < x.limit; ++px) {
            const double weight{overlap(x.start, x.end, px) * weight_y};
            const Rgba pixel{image.pixel(px, py)};
            const double alpha{static_cast<double>(pixel.a) / 255.0};
            const double weighted_alpha{weight * alpha};
            total += weight;
            visible += weighted_alpha;
            red += weighted_alpha * static_cast<double>(pixel.r);
            green += weighted_alpha * static_cast<double>(pixel.g);
            blue += weighted_alpha * static_cast<double>(pixel.b);
        }
    }
    sample.alpha = static_cast<float>(visible / total);
    if (visible > 0.0) {
        const double average_red{red / visible};
        const double average_green{green / visible};
        const double average_blue{blue / visible};
        sample.color = Rgb{takt::saturating_cast<std::uint8_t>(std::round(average_red)),
                           takt::saturating_cast<std::uint8_t>(std::round(average_green)),
                           takt::saturating_cast<std::uint8_t>(std::round(average_blue))};
        sample.luminance = luma(average_red, average_green, average_blue);
    } else {
        sample.color = Rgb{};
        sample.luminance = 0.0F;
    }
}

}  // namespace

takt::Status fit_rows(const std::uint32_t image_width, const std::uint32_t image_height, const std::uint32_t columns,
                      const float cell_aspect, std::uint32_t& rows) noexcept {
    const bool valid{(image_width != 0U) && (image_height != 0U) && (columns != 0U) && (columns <= kMaxCanvasSide) &&
                     std::isfinite(cell_aspect) && (cell_aspect >= 0.1F) && (cell_aspect <= 10.0F)};
    if (!valid) {
        return takt::Status::kInvalidArgument;
    }
    const double value{static_cast<double>(columns) *
                       (static_cast<double>(image_height) / static_cast<double>(image_width)) *
                       static_cast<double>(cell_aspect)};
    const std::uint32_t rounded{takt::saturating_cast<std::uint32_t>(std::round(value))};
    rows = std::min(std::max(rounded, 1U), kMaxCanvasSide);
    return takt::Status::kOk;
}

takt::Status resample(const Image& image, const std::uint32_t width, const std::uint32_t height,
                      SampleGrid& grid) noexcept {
    if (image.empty()) {
        grid.clear();
        return takt::Status::kInvalidArgument;
    }
    const takt::Status status{grid.reset(width, height)};
    if (!takt::is_ok(status)) {
        return status;
    }
    for (std::uint32_t sy{0U}; sy < height; ++sy) {
        for (std::uint32_t sx{0U}; sx < width; ++sx) {
            resample_sample(image, sx, sy, width, height, grid.at(sx, sy));
        }
    }
    return takt::Status::kOk;
}

}  // namespace letter
