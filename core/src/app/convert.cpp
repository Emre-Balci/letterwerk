// The facade: format detection, loading a file, and the whole pipeline, as letter/app/convert.hpp specifies.
#include "letter/app/convert.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "letter/codec/bmp.hpp"
#include "letter/codec/pnm.hpp"
#include "letter/codec/stb.hpp"
#include "letter/limits.hpp"
#include "letter/render/glyphs.hpp"
#include "takt/file/file.hpp"
#include "takt/file/whole_file.hpp"
#include "takt/numeric/integer.hpp"

namespace letter {

namespace {

constexpr float kMinimumCellAspect{0.1F};
constexpr float kMaximumCellAspect{10.0F};
constexpr float kMaximumEdgeThreshold{1.5F};

[[nodiscard]] bool is_known_mode(const Mode mode) noexcept {
    return static_cast<std::uint8_t>(mode) <= static_cast<std::uint8_t>(Mode::kBraille);
}

[[nodiscard]] bool is_known_dither(const Dither dither) noexcept {
    return static_cast<std::uint8_t>(dither) <= static_cast<std::uint8_t>(Dither::kBayer8);
}

/// The checks of adjust(), which convert() makes before any step.
[[nodiscard]] bool are_adjustments_valid(const Adjustments& adjustments) noexcept {
    return (static_cast<std::uint8_t>(adjustments.levels) <= static_cast<std::uint8_t>(Levels::kEqualize)) &&
           std::isfinite(adjustments.contrast) && (adjustments.contrast >= 0.0F) &&
           (adjustments.contrast <= 10.0F) && std::isfinite(adjustments.brightness) &&
           (adjustments.brightness >= -1.0F) && (adjustments.brightness <= 1.0F) &&
           std::isfinite(adjustments.gamma) && (adjustments.gamma >= 0.1F) && (adjustments.gamma <= 10.0F);
}

/// @return true if @p data starts with all of @p signature.
template <std::size_t N>
[[nodiscard]] bool starts_with(const takt::Span<const std::uint8_t> data,
                               const std::array<std::uint8_t, N>& signature) noexcept {
    bool same{data.size() >= N};
    for (std::size_t index{0U}; same && (index < N); ++index) {
        same = data[index] == signature[index];
    }
    return same;
}

[[nodiscard]] bool are_options_valid(const ConvertOptions& options) noexcept {
    return (options.columns >= 1U) && (options.columns <= kMaxCanvasSide) && (options.rows <= kMaxCanvasSide) &&
           std::isfinite(options.cell_aspect) && (options.cell_aspect >= kMinimumCellAspect) &&
           (options.cell_aspect <= kMaximumCellAspect) && std::isfinite(options.edge_threshold) &&
           (options.edge_threshold > 0.0F) && (options.edge_threshold <= kMaximumEdgeThreshold) &&
           is_known_mode(options.mode) && is_known_dither(options.dither) &&
           are_adjustments_valid(options.adjustments);
}

}  // namespace

ImageFormat detect_format(const takt::Span<const std::uint8_t> data) noexcept {
    constexpr std::array<std::uint8_t, 8U> kPngSignature{0x89U, 0x50U, 0x4EU, 0x47U, 0x0DU, 0x0AU, 0x1AU, 0x0AU};
    constexpr std::array<std::uint8_t, 3U> kJpegSignature{0xFFU, 0xD8U, 0xFFU};
    constexpr std::array<std::uint8_t, 6U> kGif87{0x47U, 0x49U, 0x46U, 0x38U, 0x37U, 0x61U};  // "GIF87a"
    constexpr std::array<std::uint8_t, 6U> kGif89{0x47U, 0x49U, 0x46U, 0x38U, 0x39U, 0x61U};  // "GIF89a"
    if (data.size() < 2U) {
        return ImageFormat::kUnknown;
    }
    const std::uint8_t first{data[0U]};
    const std::uint8_t second{data[1U]};
    if ((first == static_cast<std::uint8_t>('B')) && (second == static_cast<std::uint8_t>('M'))) {
        return ImageFormat::kBmp;
    }
    if ((first == static_cast<std::uint8_t>('P')) && (second >= static_cast<std::uint8_t>('1')) &&
        (second <= static_cast<std::uint8_t>('7'))) {
        return ImageFormat::kPnm;
    }
    if (starts_with(data, kPngSignature)) {
        return ImageFormat::kPng;
    }
    if (starts_with(data, kJpegSignature)) {
        return ImageFormat::kJpeg;
    }
    if (starts_with(data, kGif87) || starts_with(data, kGif89)) {
        return ImageFormat::kGif;
    }
    return ImageFormat::kUnknown;
}

takt::Status decode_image(const takt::Span<const std::uint8_t> data, Image& image) noexcept {
    image.clear();
    switch (detect_format(data)) {
        case ImageFormat::kPnm:
            return decode_pnm(data, image);
        case ImageFormat::kBmp:
            return decode_bmp(data, image);
        case ImageFormat::kPng:
        case ImageFormat::kJpeg:
        case ImageFormat::kGif:
            return decode_stb(data, image);
        case ImageFormat::kUnknown:
            return takt::Status::kNotSupported;
    }
    return takt::Status::kNotSupported;
}

takt::Status load_image(const char* const path, Image& image) noexcept {
    image.clear();
    if (path == nullptr) {
        return takt::Status::kInvalidArgument;
    }
    const takt::Result<std::uint64_t> size{takt::file_size(path)};
    if (!size.has_value()) {
        return size.status();
    }
    if (size.value() == 0U) {
        return takt::Status::kInvalidArgument;
    }
    if (size.value() > kMaxImageFileBytes) {
        return takt::Status::kResourceLimit;
    }
    std::vector<std::uint8_t> data(static_cast<std::size_t>(size.value()));
    const takt::Result<std::size_t> read{
        takt::read_file(path, takt::Span<std::uint8_t>{data.data(), data.size()})};
    if (!read.has_value()) {
        return read.status();
    }
    if (read.value() == 0U) {
        return takt::Status::kInvalidArgument;
    }
    return decode_image(takt::Span<const std::uint8_t>{data.data(), read.value()}, image);
}

takt::Status convert(const Image& image, const ConvertOptions& options, Canvas& canvas) noexcept {
    canvas.clear();
    if (image.empty() || !are_options_valid(options)) {
        return takt::Status::kInvalidArgument;
    }
    std::uint32_t rows{options.rows};
    if (rows == 0U) {
        const takt::Status status{
            fit_rows(image.width(), image.height(), options.columns, options.cell_aspect, rows)};
        if (!takt::is_ok(status)) {
            return status;
        }
    }
    std::uint32_t horizontal_samples{1U};
    std::uint32_t vertical_samples{1U};
    switch (options.mode) {
        case Mode::kRamp:
        case Mode::kEdges:
            break;
        case Mode::kBlocks:
            vertical_samples = 2U;
            break;
        case Mode::kBraille:
            horizontal_samples = 2U;
            vertical_samples = 4U;
            break;
    }
    SampleGrid grid{};
    takt::Status status{
        resample(image, options.columns * horizontal_samples, rows * vertical_samples, grid)};
    if (!takt::is_ok(status)) {
        return status;
    }
    status = adjust(grid, options.adjustments);
    if (!takt::is_ok(status)) {
        return status;
    }
    const bool needs_quantisation{(options.mode != Mode::kBlocks) || !options.block_color};
    std::vector<std::uint8_t> levels{};
    if (needs_quantisation) {
        const std::uint32_t level_count{
            ((options.mode == Mode::kRamp) || (options.mode == Mode::kEdges))
                ? takt::saturating_narrow<std::uint32_t>(options.ramp.size())
                : 2U};
        status = quantize(grid, level_count, options.dither, levels);
        if (!takt::is_ok(status)) {
            return status;
        }
    }
    switch (options.mode) {
        case Mode::kRamp:
            return render_ramp(grid, levels, options.ramp, canvas);
        case Mode::kEdges:
            return render_edges(grid, levels, options.ramp, options.edge_threshold, options.edge_fill, canvas);
        case Mode::kBlocks:
            return render_blocks(grid, levels, options.block_color, canvas);
        case Mode::kBraille:
            return render_braille(grid, levels, canvas);
    }
    return takt::Status::kOk;
}

}  // namespace letter
