/// @file gif.cpp
/// @brief Animated GIF: every frame, decoded with stb_image (external/stb, third-party).

#include "letter/codec/gif.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <utility>

#include "stb_image.h"

namespace letter {

namespace {

constexpr std::size_t kHeaderAndScreenBytes{13U};
constexpr std::size_t kImageDescriptorBytes{9U};
constexpr std::uint8_t kExtensionIntroducer{0x21U};
constexpr std::uint8_t kImageSeparator{0x2CU};
constexpr std::uint8_t kTrailer{0x3BU};
constexpr std::uint8_t kColorTableFlag{0x80U};
constexpr std::uint8_t kColorTableSizeMask{0x07U};
constexpr std::uint8_t kChannelsPerColor{3U};
constexpr std::int32_t kMaxStbBytes{2147483647};

[[nodiscard]] bool is_gif_signature(const takt::Span<const std::uint8_t> data) noexcept {
    return (data[0U] == 0x47U) && (data[1U] == 0x49U) && (data[2U] == 0x46U) && (data[3U] == 0x38U) &&
           ((data[4U] == 0x37U) || (data[4U] == 0x39U)) && (data[5U] == 0x61U);
}

[[nodiscard]] std::uint32_t read_u16_le(const takt::Span<const std::uint8_t> data,
                                        const std::size_t offset) noexcept {
    return static_cast<std::uint32_t>(data[offset]) |
           (static_cast<std::uint32_t>(data[offset + 1U]) << 8U);
}

[[nodiscard]] std::size_t color_table_bytes(const std::uint8_t packed) noexcept {
    const std::size_t bits{(packed & kColorTableSizeMask) + 1U};
    return static_cast<std::size_t>(kChannelsPerColor) * (std::size_t{1U} << bits);
}

/// Skips the colour table that @p packed describes, if there is one, starting at @p offset.
[[nodiscard]] takt::Status skip_color_table(const takt::Span<const std::uint8_t> data,
                                              const std::uint8_t packed, std::size_t& offset) noexcept {
    if ((packed & kColorTableFlag) == 0U) {
        return takt::Status::kOk;
    }
    const std::size_t count{color_table_bytes(packed)};
    if (!data.in_bounds(offset, count)) {
        return takt::Status::kInvalidArgument;
    }
    offset += count;
    return takt::Status::kOk;
}

/// Skips the data sub-blocks that start at @p offset, up to and including the zero length byte.
[[nodiscard]] takt::Status skip_sub_blocks(const takt::Span<const std::uint8_t> data,
                                             std::size_t& offset) noexcept {
    while (offset < data.size()) {
        const std::size_t count{static_cast<std::size_t>(data[offset])};
        ++offset;
        if (count == 0U) {
            return takt::Status::kOk;
        }
        if (!data.in_bounds(offset, count)) {
            return takt::Status::kInvalidArgument;
        }
        offset += count;
    }
    return takt::Status::kInvalidArgument;
}

/// Skips what follows an image descriptor whose last byte is @p packed: the local colour table, the LZW minimum
/// code size and the data sub-blocks.
[[nodiscard]] takt::Status skip_image_data(const takt::Span<const std::uint8_t> data, const std::uint8_t packed,
                                           std::size_t& offset) noexcept {
    const takt::Status table_status{skip_color_table(data, packed, offset)};
    if (!takt::is_ok(table_status)) {
        return table_status;
    }
    if (offset >= data.size()) {
        return takt::Status::kInvalidArgument;  // the LZW minimum code size
    }
    ++offset;
    return skip_sub_blocks(data, offset);
}

}  // namespace

takt::Status count_gif_frames(const takt::Span<const std::uint8_t> data, GifLayout& layout) noexcept {
    layout = GifLayout{};
    if (data.size() < kHeaderAndScreenBytes) {
        return takt::Status::kInvalidArgument;
    }
    if (!is_gif_signature(data)) {
        return takt::Status::kInvalidArgument;
    }
    const std::uint32_t width{read_u16_le(data, 6U)};
    const std::uint32_t height{read_u16_le(data, 8U)};
    std::size_t offset{kHeaderAndScreenBytes};
    const takt::Status table_status{skip_color_table(data, data[10U], offset)};
    if (!takt::is_ok(table_status)) {
        return table_status;
    }
    std::uint32_t frames{0U};
    while (offset < data.size()) {
        const std::uint8_t block{data[offset]};
        ++offset;
        switch (block) {
            case kTrailer:
                offset = data.size();
                break;
            case kExtensionIntroducer: {
                if (offset >= data.size()) {
                    return takt::Status::kInvalidArgument;
                }
                ++offset;  // the extension's label
                const takt::Status status{skip_sub_blocks(data, offset)};
                if (!takt::is_ok(status)) {
                    return status;
                }
                break;
            }
            case kImageSeparator: {
                if (!data.in_bounds(offset, kImageDescriptorBytes)) {
                    return takt::Status::kInvalidArgument;
                }
                const std::uint8_t packed{data[offset + 8U]};
                offset += kImageDescriptorBytes;
                ++frames;
                if (frames > kMaxAnimationFrames) {
                    return takt::Status::kResourceLimit;
                }
                const takt::Status status{skip_image_data(data, packed, offset)};
                if (!takt::is_ok(status)) {
                    return status;
                }
                break;
            }
            default:
                return takt::Status::kInvalidArgument;
        }
    }
    if (frames == 0U) {
        return takt::Status::kInvalidArgument;
    }
    layout.width = width;
    layout.height = height;
    layout.frames = frames;
    return takt::Status::kOk;
}

takt::Status decode_gif_animation(const takt::Span<const std::uint8_t> data,
                                    std::vector<AnimationFrame>& frames) noexcept {
    frames.clear();
    if (data.empty()) {
        return takt::Status::kInvalidArgument;
    }
    if (data.size() > static_cast<std::size_t>(kMaxStbBytes)) {
        return takt::Status::kResourceLimit;
    }
    GifLayout layout{};
    takt::Status status{count_gif_frames(data, layout)};
    if (!takt::is_ok(status)) {
        return status;
    }
    status = check_image_size(static_cast<std::uint64_t>(layout.width), static_cast<std::uint64_t>(layout.height));
    if (!takt::is_ok(status)) {
        return status;
    }
    const std::uint64_t pixels_per_frame{static_cast<std::uint64_t>(layout.width) * layout.height};
    const std::uint64_t total_pixels{static_cast<std::uint64_t>(layout.frames) * pixels_per_frame};
    if (total_pixels > kMaxAnimationPixels) {
        return takt::Status::kResourceLimit;
    }

    int* delays{nullptr};
    int width{0};
    int height{0};
    int frame_count{0};
    int components{0};
    const int length{static_cast<int>(data.size())};
    stbi_uc* const decoded{stbi_load_gif_from_memory(data.data(), length, &delays, &width, &height, &frame_count,
                                                     &components, 4)};
    if (decoded == nullptr) {
        stbi_image_free(delays);
        return takt::Status::kInvalidArgument;
    }
    const bool sizes_match{(width >= 0) && (height >= 0) && (frame_count >= 0) &&
                           (static_cast<std::uint32_t>(width) == layout.width) &&
                           (static_cast<std::uint32_t>(height) == layout.height) &&
                           (static_cast<std::uint32_t>(frame_count) == layout.frames)};
    if (!sizes_match) {
        stbi_image_free(decoded);
        stbi_image_free(delays);
        return takt::Status::kInvalidArgument;
    }

    const std::size_t frame_bytes{static_cast<std::size_t>(layout.width) * layout.height * sizeof(Rgba)};
    frames.reserve(layout.frames);
    for (std::uint32_t index{0U}; index < layout.frames; ++index) {
        AnimationFrame frame{};
        status = frame.image.reset(layout.width, layout.height, Rgba{});
        if (!takt::is_ok(status)) {
            stbi_image_free(decoded);
            stbi_image_free(delays);
            frames.clear();
            return status;
        }
        const std::size_t offset{static_cast<std::size_t>(index) * frame_bytes};
        std::memcpy(frame.image.pixels().data(), decoded + offset, frame_bytes);
        if (delays != nullptr) {
            const int delay{delays[static_cast<std::size_t>(index)]};
            if (delay > 0) {
                frame.delay_ms = static_cast<std::uint32_t>(delay);
            }
        }
        frames.push_back(std::move(frame));
    }
    stbi_image_free(decoded);
    stbi_image_free(delays);
    return takt::Status::kOk;
}

}  // namespace letter
