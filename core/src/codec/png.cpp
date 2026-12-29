/// @file png.cpp
/// @brief PNG encoding with stb_image_write (external/stb, third-party).

#include "letter/codec/png.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

#include "stb_image_write.h"
#include "takt/containers/span.hpp"
#include "takt/core/status.hpp"
#include "takt/file/whole_file.hpp"

namespace letter {

namespace {

constexpr std::int32_t kChannels{4};
constexpr std::uint32_t kPermissions{0x1A4U};

void append_bytes(void* const context, void* const data, const int size) noexcept {
    if ((data == nullptr) || (size <= 0)) {
        return;
    }
    auto* const bytes{static_cast<std::vector<std::uint8_t>*>(context)};
    const auto* const first{static_cast<const std::uint8_t*>(data)};
    const std::size_t count{static_cast<std::size_t>(size)};
    bytes->insert(bytes->end(), first, first + count);
}

}  // namespace

takt::Status encode_png(const Image& image, std::vector<std::uint8_t>& out) noexcept {
    out.clear();
    if (image.empty()) {
        return takt::Status::kInvalidArgument;
    }
    const int stride{static_cast<int>(image.width() * static_cast<std::uint32_t>(kChannels))};
    const int written{stbi_write_png_to_func(append_bytes, &out, static_cast<int>(image.width()),
                                             static_cast<int>(image.height()), kChannels, image.pixels().data(),
                                             stride)};
    if (written == 0) {
        out.clear();
        return takt::Status::kResourceLimit;
    }
    return takt::Status::kOk;
}

takt::Status save_png(const char* const path, const Image& image) noexcept {
    if ((path == nullptr) || image.empty()) {
        return takt::Status::kInvalidArgument;
    }
    std::vector<std::uint8_t> bytes{};
    const takt::Status status{encode_png(image, bytes)};
    if (!takt::is_ok(status)) {
        return status;
    }
    return takt::write_file(path, takt::Span<const std::uint8_t>{bytes.data(), bytes.size()}, kPermissions);
}

}  // namespace letter
