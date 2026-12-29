/// @file stb.cpp
/// @brief PNG, JPEG and GIF, decoded with stb_image (external/stb, third-party).

#include "letter/codec/stb.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>

#include "stb_image.h"

namespace letter {

namespace {

// stb_image takes its lengths as int.
constexpr std::int32_t kMaxStbBytes{2147483647};

}  // namespace

takt::Status decode_stb(const takt::Span<const std::uint8_t> data, Image& image) noexcept {
    image.clear();
    if (data.empty()) {
        return takt::Status::kInvalidArgument;
    }
    if (data.size() > static_cast<std::size_t>(kMaxStbBytes)) {
        return takt::Status::kResourceLimit;
    }
    const int length{static_cast<int>(data.size())};
    int width{0};
    int height{0};
    int components{0};
    if (stbi_info_from_memory(data.data(), length, &width, &height, &components) == 0) {
        return takt::Status::kInvalidArgument;
    }
    const takt::Status size_status{
        check_image_size(static_cast<std::uint64_t>(width), static_cast<std::uint64_t>(height))};
    if (!takt::is_ok(size_status)) {
        return size_status;
    }
    const int info_width{width};
    const int info_height{height};
    stbi_uc* const decoded{stbi_load_from_memory(data.data(), length, &width, &height, &components, 4)};
    if (decoded == nullptr) {
        return takt::Status::kInvalidArgument;
    }
    if ((width != info_width) || (height != info_height)) {
        stbi_image_free(decoded);
        return takt::Status::kInvalidArgument;
    }
    const takt::Status reset_status{
        image.reset(static_cast<std::uint32_t>(width), static_cast<std::uint32_t>(height), Rgba{})};
    if (!takt::is_ok(reset_status)) {
        stbi_image_free(decoded);
        return reset_status;
    }
    // stb_image's buffer is RGBA with rows from the top, the same bytes as Image's pixels.
    std::memcpy(image.pixels().data(), decoded, image.pixels().size() * sizeof(Rgba));
    stbi_image_free(decoded);
    return takt::Status::kOk;
}

}  // namespace letter
