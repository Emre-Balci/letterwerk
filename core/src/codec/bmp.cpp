/// @file bmp.cpp
/// @brief Windows bitmaps (BMP): decoding the common uncompressed kinds, and encoding 24-bit BMP.

#include "letter/codec/bmp.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

#include "letter/image/image.hpp"
#include "takt/containers/span.hpp"
#include "takt/core/status.hpp"

namespace letter {

namespace {

constexpr std::uint32_t kFileHeaderBytes{14U};
constexpr std::uint16_t kPlanes{1U};
constexpr std::uint32_t kCompressionRgb{0U};
constexpr std::uint32_t kCompressionBitfields{3U};
constexpr std::uint16_t kBitsOne{1U};
constexpr std::uint16_t kBitsFour{4U};
constexpr std::uint16_t kBitsEight{8U};
constexpr std::uint16_t kBitsSixteen{16U};
constexpr std::uint16_t kBitsTwentyFour{24U};
constexpr std::uint16_t kBitsThirtyTwo{32U};
constexpr std::uint32_t kMaskRed555{0x7C00U};
constexpr std::uint32_t kMaskGreen555{0x03E0U};
constexpr std::uint32_t kMaskBlue555{0x001FU};
constexpr std::uint32_t kMaskRed888{0x00FF0000U};
constexpr std::uint32_t kMaskGreen888{0x0000FF00U};
constexpr std::uint32_t kMaskBlue888{0x000000FFU};

/// The fields of a BMP that the decoder uses, already checked.
struct BmpInfo final {
    std::uint32_t info_size{0U};
    std::int64_t width{0};
    std::int64_t height{0};
    std::uint64_t height_abs{0U};
    std::uint16_t bits{0U};
    std::uint32_t compression{0U};
    std::uint32_t colours_used{0U};
    std::uint32_t off_bits{0U};
    bool palette{false};
    bool bitfields{false};
    std::uint32_t red_mask{0U};
    std::uint32_t green_mask{0U};
    std::uint32_t blue_mask{0U};
    std::uint32_t alpha_mask{0U};
    std::uint64_t palette_start{0U};
    std::uint64_t palette_entries{0U};
    std::uint64_t row_size{0U};
};

[[nodiscard]] std::uint16_t read_le16(const takt::Span<const std::uint8_t> data, const std::size_t offset) noexcept {
    return static_cast<std::uint16_t>(static_cast<std::uint16_t>(data[offset]) |
                                      (static_cast<std::uint16_t>(data[offset + 1U]) << 8U));
}

[[nodiscard]] std::uint32_t read_le32(const takt::Span<const std::uint8_t> data, const std::size_t offset) noexcept {
    return static_cast<std::uint32_t>(data[offset]) |
           (static_cast<std::uint32_t>(data[offset + 1U]) << 8U) |
           (static_cast<std::uint32_t>(data[offset + 2U]) << 16U) |
           (static_cast<std::uint32_t>(data[offset + 3U]) << 24U);
}

/// @return the 32 bits at @p offset as a two's complement number, without ever negating an int32.
[[nodiscard]] std::int64_t read_int32(const takt::Span<const std::uint8_t> data, const std::size_t offset) noexcept {
    const std::uint32_t raw{read_le32(data, offset)};
    std::int64_t value{static_cast<std::int64_t>(raw)};
    if (raw > 0x7FFFFFFFU) {
        value -= std::int64_t{1} << 32U;
    }
    return value;
}

[[nodiscard]] bool is_known_info_size(const std::uint32_t size) noexcept {
    return (size == 40U) || (size == 52U) || (size == 56U) || (size == 108U) || (size == 124U);
}

[[nodiscard]] bool is_palette_kind(const std::uint16_t bits, const std::uint32_t compression) noexcept {
    return (compression == kCompressionRgb) &&
           ((bits == kBitsOne) || (bits == kBitsFour) || (bits == kBitsEight));
}

[[nodiscard]] bool is_bgr_kind(const std::uint16_t bits, const std::uint32_t compression) noexcept {
    return (compression == kCompressionRgb) && (bits == kBitsTwentyFour);
}

[[nodiscard]] bool is_mask_kind(const std::uint16_t bits, const std::uint32_t compression) noexcept {
    return ((bits == kBitsSixteen) || (bits == kBitsThirtyTwo)) &&
           ((compression == kCompressionRgb) || (compression == kCompressionBitfields));
}

/// @return the number of trailing zero bits of @p mask, at most 32 (32 for zero), counted bit by bit because
///         MSVC has no compiler built-in for it.
[[nodiscard]] std::uint32_t trailing_zeros(std::uint32_t mask) noexcept {
    std::uint32_t count{0U};
    while (((mask & 1U) == 0U) && (count < 32U)) {
        mask >>= 1U;
        ++count;
    }
    return count;
}

/// @return true for zero, or for one run of consecutive set bits.
[[nodiscard]] bool is_mask_run(const std::uint32_t mask) noexcept {
    bool run{true};
    if (mask != 0U) {
        const std::uint32_t shifted{mask >> trailing_zeros(mask)};
        run = ((shifted & (shifted + 1U)) == 0U);
    }
    return run;
}

/// @return the 8-bit channel of @p pixel selected by @p mask, scaled so that the mask's maximum is 255.
[[nodiscard]] std::uint8_t channel_value(const std::uint32_t pixel, const std::uint32_t mask) noexcept {
    std::uint8_t value{0U};
    if (mask != 0U) {
        const std::uint32_t shift{trailing_zeros(mask)};
        const std::uint32_t max{mask >> shift};
        const std::uint64_t raw{static_cast<std::uint64_t>((pixel & mask) >> shift)};
        const std::uint64_t scaled{((raw * 255U) + (static_cast<std::uint64_t>(max) / 2U)) /
                                   static_cast<std::uint64_t>(max)};
        value = static_cast<std::uint8_t>(scaled);
    }
    return value;
}

[[nodiscard]] takt::Status read_bitfields_masks(const takt::Span<const std::uint8_t> data,
                                                  const std::uint32_t info_size, BmpInfo& info) noexcept {
    if (info_size == 40U) {
        if (!data.in_bounds(kFileHeaderBytes + 40U, 12U)) {
            return takt::Status::kInvalidArgument;
        }
        info.red_mask = read_le32(data, kFileHeaderBytes + 40U);
        info.green_mask = read_le32(data, kFileHeaderBytes + 44U);
        info.blue_mask = read_le32(data, kFileHeaderBytes + 48U);
    } else {
        info.red_mask = read_le32(data, kFileHeaderBytes + 40U);
        info.green_mask = read_le32(data, kFileHeaderBytes + 44U);
        info.blue_mask = read_le32(data, kFileHeaderBytes + 48U);
        if (info_size >= 56U) {
            info.alpha_mask = read_le32(data, kFileHeaderBytes + 52U);
        }
    }
    if (!is_mask_run(info.red_mask) || !is_mask_run(info.green_mask) || !is_mask_run(info.blue_mask) ||
        !is_mask_run(info.alpha_mask)) {
        return takt::Status::kInvalidArgument;
    }
    return takt::Status::kOk;
}

[[nodiscard]] takt::Status resolve_palette(const BmpInfo& info, std::uint64_t& entries) noexcept {
    const std::uint32_t max_entries{1U << info.bits};
    if (info.colours_used > max_entries) {
        return takt::Status::kInvalidArgument;
    }
    const std::uint64_t off_bits{static_cast<std::uint64_t>(info.off_bits)};
    if (off_bits < info.palette_start) {
        return takt::Status::kInvalidArgument;
    }
    const std::uint64_t wanted{(info.colours_used == 0U) ? static_cast<std::uint64_t>(max_entries)
                                                         : static_cast<std::uint64_t>(info.colours_used)};
    const std::uint64_t available{(off_bits - info.palette_start) / 4U};
    entries = (wanted < available) ? wanted : available;
    return takt::Status::kOk;
}

[[nodiscard]] bool rows_fit(const takt::Span<const std::uint8_t> data, const BmpInfo& info,
                            const std::uint64_t header_end) noexcept {
    bool fits{static_cast<std::uint64_t>(info.off_bits) >= header_end};
    const std::uint64_t data_size{data.size()};
    if (fits) {
        fits = (static_cast<std::uint64_t>(info.off_bits) <= data_size) &&
               ((info.row_size * info.height_abs) <= (data_size - static_cast<std::uint64_t>(info.off_bits)));
    }
    return fits;
}

[[nodiscard]] takt::Status parse_header(const takt::Span<const std::uint8_t> data, BmpInfo& info) noexcept {
    // 1. The file header and the info header's size field.
    if ((data.size() < 18U) || (data[0U] != static_cast<std::uint8_t>('B')) ||
        (data[1U] != static_cast<std::uint8_t>('M'))) {
        return takt::Status::kInvalidArgument;
    }
    // 2. The info header's kind.
    info.info_size = read_le32(data, kFileHeaderBytes);
    if (!is_known_info_size(info.info_size)) {
        return takt::Status::kNotSupported;
    }
    // 3. The whole info header.
    if (!data.in_bounds(kFileHeaderBytes, static_cast<std::size_t>(info.info_size))) {
        return takt::Status::kInvalidArgument;
    }
    // 4. The common fields.
    info.width = read_int32(data, kFileHeaderBytes + 4U);
    info.height = read_int32(data, kFileHeaderBytes + 8U);
    const std::uint16_t planes{read_le16(data, kFileHeaderBytes + 12U)};
    info.bits = read_le16(data, kFileHeaderBytes + 14U);
    info.compression = read_le32(data, kFileHeaderBytes + 16U);
    info.colours_used = read_le32(data, kFileHeaderBytes + 32U);
    info.off_bits = read_le32(data, 10U);
    if ((planes != kPlanes) || (info.width < 1) || (info.height == 0)) {
        return takt::Status::kInvalidArgument;
    }
    // 5. The kind.
    info.palette = is_palette_kind(info.bits, info.compression);
    const bool bgr{is_bgr_kind(info.bits, info.compression)};
    const bool masks{is_mask_kind(info.bits, info.compression)};
    if (!info.palette && !bgr && !masks) {
        return takt::Status::kNotSupported;
    }
    // 6. The size of the picture.
    info.height_abs = (info.height < 0) ? static_cast<std::uint64_t>(-info.height)
                                        : static_cast<std::uint64_t>(info.height);
    const takt::Status size_status{check_image_size(static_cast<std::uint64_t>(info.width), info.height_abs)};
    if (!takt::is_ok(size_status)) {
        return size_status;
    }
    // 7. The masks.
    info.bitfields = (info.compression == kCompressionBitfields);
    if (info.bitfields) {
        const takt::Status mask_status{read_bitfields_masks(data, info.info_size, info)};
        if (!takt::is_ok(mask_status)) {
            return mask_status;
        }
    } else if (info.bits == kBitsSixteen) {
        info.red_mask = kMaskRed555;
        info.green_mask = kMaskGreen555;
        info.blue_mask = kMaskBlue555;
    } else if (info.bits == kBitsThirtyTwo) {
        info.red_mask = kMaskRed888;
        info.green_mask = kMaskGreen888;
        info.blue_mask = kMaskBlue888;
    } else {
        // 24 bits read the bytes directly; there are no masks.
    }
    // 8. The palette.
    info.palette_start = kFileHeaderBytes + static_cast<std::uint64_t>(info.info_size);
    if (info.palette) {
        const takt::Status palette_status{resolve_palette(info, info.palette_entries)};
        if (!takt::is_ok(palette_status)) {
            return palette_status;
        }
    }
    // 9. The rows.
    const std::uint64_t extra_masks{((info.bitfields && (info.info_size == 40U)) ? 12U : 0U)};
    const std::uint64_t header_end{kFileHeaderBytes + static_cast<std::uint64_t>(info.info_size) + extra_masks};
    info.row_size = (((static_cast<std::uint64_t>(info.width) * info.bits) + 31U) / 32U) * 4U;
    if (!rows_fit(data, info, header_end)) {
        return takt::Status::kInvalidArgument;
    }
    return takt::Status::kOk;
}

[[nodiscard]] Rgba masked_color(const std::uint32_t pixel, const BmpInfo& info) noexcept {
    const std::uint8_t alpha{(info.alpha_mask == 0U) ? static_cast<std::uint8_t>(255U)
                                                     : channel_value(pixel, info.alpha_mask)};
    return Rgba{channel_value(pixel, info.red_mask), channel_value(pixel, info.green_mask),
                channel_value(pixel, info.blue_mask), alpha};
}

[[nodiscard]] std::uint32_t palette_index(const takt::Span<const std::uint8_t> data, const BmpInfo& info,
                                          const std::uint64_t row_start, const std::uint32_t x) noexcept {
    const std::size_t start{static_cast<std::size_t>(row_start)};
    std::uint32_t index{0U};
    if (info.bits == kBitsEight) {
        index = static_cast<std::uint32_t>(data[start + x]);
    } else if (info.bits == kBitsFour) {
        const std::uint8_t packed{data[start + (x / 2U)]};
        index = ((x % 2U) == 0U) ? static_cast<std::uint32_t>(packed >> 4U) : (packed & 0x0FU);
    } else {
        const std::uint8_t packed{data[start + (x / 8U)]};
        index = (static_cast<std::uint32_t>(packed) >> (7U - (x % 8U))) & 1U;
    }
    return index;
}

[[nodiscard]] takt::Status read_pixel(const takt::Span<const std::uint8_t> data, const BmpInfo& info,
                                        const std::uint64_t row_start, const std::uint32_t x, Rgba& color) noexcept {
    takt::Status status{takt::Status::kOk};
    const std::size_t start{static_cast<std::size_t>(row_start)};
    if (info.palette) {
        const std::uint32_t index{palette_index(data, info, row_start, x)};
        if (index >= info.palette_entries) {
            status = takt::Status::kInvalidArgument;
        } else {
            const std::size_t entry{static_cast<std::size_t>(info.palette_start) +
                                    (static_cast<std::size_t>(index) * 4U)};
            color = Rgba{data[entry + 2U], data[entry + 1U], data[entry], static_cast<std::uint8_t>(255U)};
        }
    } else if (info.bits == kBitsTwentyFour) {
        const std::size_t pixel_start{start + (static_cast<std::size_t>(x) * 3U)};
        color = Rgba{data[pixel_start + 2U], data[pixel_start + 1U], data[pixel_start],
                     static_cast<std::uint8_t>(255U)};
    } else if (info.bits == kBitsSixteen) {
        const std::uint32_t pixel{read_le16(data, start + (static_cast<std::size_t>(x) * 2U))};
        color = masked_color(pixel, info);
    } else {
        const std::uint32_t pixel{read_le32(data, start + (static_cast<std::size_t>(x) * 4U))};
        color = masked_color(pixel, info);
    }
    return status;
}

[[nodiscard]] takt::Status decode_rows(const takt::Span<const std::uint8_t> data, const BmpInfo& info,
                                         Image& image) noexcept {
    takt::Status status{takt::Status::kOk};
    for (std::uint32_t y{0U}; takt::is_ok(status) && (y < image.height()); ++y) {
        const std::uint64_t stored_y{(info.height > 0) ? (info.height_abs - 1U - y) : y};
        const std::uint64_t row_start{static_cast<std::uint64_t>(info.off_bits) + (stored_y * info.row_size)};
        for (std::uint32_t x{0U}; takt::is_ok(status) && (x < image.width()); ++x) {
            Rgba color{};
            status = read_pixel(data, info, row_start, x, color);
            if (takt::is_ok(status)) {
                image.set_pixel(x, y, color);
            }
        }
    }
    if (!takt::is_ok(status)) {
        image.clear();
    }
    return status;
}

void append_le16(std::vector<std::uint8_t>& out, const std::uint16_t value) noexcept {
    const std::uint32_t wide{value};
    out.push_back(static_cast<std::uint8_t>(wide & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((wide >> 8U) & 0xFFU));
}

void append_le32(std::vector<std::uint8_t>& out, const std::uint32_t value) noexcept {
    out.push_back(static_cast<std::uint8_t>(value & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((value >> 8U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((value >> 16U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((value >> 24U) & 0xFFU));
}

}  // namespace

takt::Status decode_bmp(const takt::Span<const std::uint8_t> data, Image& image) noexcept {
    image.clear();
    BmpInfo info{};
    const takt::Status header_status{parse_header(data, info)};
    if (!takt::is_ok(header_status)) {
        return header_status;
    }
    const takt::Status reset_status{image.reset(static_cast<std::uint32_t>(info.width),
                                                  static_cast<std::uint32_t>(info.height_abs), Rgba{})};
    if (!takt::is_ok(reset_status)) {
        return reset_status;
    }
    return decode_rows(data, info, image);
}

void encode_bmp(const Image& image, std::vector<std::uint8_t>& out) noexcept {
    if (image.empty()) {
        return;
    }
    constexpr std::uint32_t kInfoHeaderBytes{40U};
    constexpr std::uint32_t kPixelsPerMetre{2835U};
    const std::uint64_t row_size{((static_cast<std::uint64_t>(image.width()) * 24U) + 31U) / 32U * 4U};
    const std::uint64_t pixel_bytes{row_size * image.height()};
    const std::uint64_t file_bytes{14U + kInfoHeaderBytes + pixel_bytes};
    const std::size_t base{out.size()};
    out.push_back(static_cast<std::uint8_t>('B'));
    out.push_back(static_cast<std::uint8_t>('M'));
    append_le32(out, static_cast<std::uint32_t>(file_bytes));
    append_le32(out, 0U);
    append_le32(out, 14U + kInfoHeaderBytes);
    append_le32(out, kInfoHeaderBytes);
    append_le32(out, image.width());
    append_le32(out, image.height());
    append_le16(out, kPlanes);
    append_le16(out, 24U);
    append_le32(out, kCompressionRgb);
    append_le32(out, static_cast<std::uint32_t>(pixel_bytes));
    append_le32(out, kPixelsPerMetre);
    append_le32(out, kPixelsPerMetre);
    append_le32(out, 0U);
    append_le32(out, 0U);
    out.resize(base + static_cast<std::size_t>(file_bytes), 0U);
    std::size_t offset{base + 54U};
    for (std::uint32_t y{0U}; y < image.height(); ++y) {
        const std::uint32_t source_y{image.height() - 1U - y};
        for (std::uint32_t x{0U}; x < image.width(); ++x) {
            const Rgba color{image.pixel(x, source_y)};
            out[offset] = color.b;
            out[offset + 1U] = color.g;
            out[offset + 2U] = color.r;
            offset += 3U;
        }
        const std::uint32_t padding{static_cast<std::uint32_t>(row_size) - (image.width() * 3U)};
        offset += padding;
    }
}

}  // namespace letter
