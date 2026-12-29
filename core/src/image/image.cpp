#include "letter/image/image.hpp"

#include <cstddef>

#include "letter/limits.hpp"
#include "takt/core/assert.hpp"

namespace letter {

takt::Status check_image_size(const std::uint64_t width, const std::uint64_t height) noexcept {
    takt::Status status{takt::Status::kOk};
    if ((width == 0U) || (height == 0U)) {
        status = takt::Status::kInvalidArgument;
    } else if ((width > kMaxImageSide) || (height > kMaxImageSide) || ((width * height) > kMaxImagePixels)) {
        // The product is only formed once both sides are at most kMaxImageSide, so it cannot overflow.
        status = takt::Status::kResourceLimit;
    }
    return status;
}

takt::Status Image::reset(const std::uint32_t width, const std::uint32_t height, const Rgba fill) noexcept {
    const takt::Status status{check_image_size(width, height)};
    if (takt::is_ok(status)) {
        width_ = width;
        height_ = height;
        pixels_.assign(static_cast<std::size_t>(width) * height, fill);
    } else {
        clear();
    }
    return status;
}

void Image::clear() noexcept {
    width_ = 0U;
    height_ = 0U;
    pixels_ = std::vector<Rgba>{};  // gives the memory back, unlike clear()
}

Rgba Image::pixel(const std::uint32_t x, const std::uint32_t y) const noexcept {
    TAKT_ASSERT((x < width_) && (y < height_));
    return pixels_[(static_cast<std::size_t>(y) * width_) + x];
}

void Image::set_pixel(const std::uint32_t x, const std::uint32_t y, const Rgba color) noexcept {
    TAKT_ASSERT((x < width_) && (y < height_));
    pixels_[(static_cast<std::size_t>(y) * width_) + x] = color;
}

bool operator==(const Image& lhs, const Image& rhs) noexcept {
    bool same{(lhs.width() == rhs.width()) && (lhs.height() == rhs.height())};
    for (std::uint32_t y{0U}; same && (y < lhs.height()); ++y) {
        for (std::uint32_t x{0U}; same && (x < lhs.width()); ++x) {
            same = lhs.pixel(x, y) == rhs.pixel(x, y);
        }
    }
    return same;
}

bool operator!=(const Image& lhs, const Image& rhs) noexcept {
    return !(lhs == rhs);
}

}  // namespace letter
