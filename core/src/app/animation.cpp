/// @file animation.cpp
/// @brief Loading a picture file as an animation.

#include "letter/app/animation.hpp"

#include <cstddef>
#include <cstdint>
#include <utility>

#include "letter/app/convert.hpp"
#include "letter/image/image.hpp"
#include "letter/limits.hpp"
#include "takt/file/file.hpp"
#include "takt/file/whole_file.hpp"

namespace letter {

takt::Status decode_animation(const takt::Span<const std::uint8_t> data, std::vector<AnimationFrame>& frames) noexcept {
    frames.clear();
    if (detect_format(data) == ImageFormat::kGif) {
        return decode_gif_animation(data, frames);
    }
    Image image{};
    const takt::Status status{decode_image(data, image)};
    if (!takt::is_ok(status)) {
        return status;
    }
    frames.push_back(AnimationFrame{std::move(image), 0U});
    return takt::Status::kOk;
}

takt::Status load_animation(const char* const path, std::vector<AnimationFrame>& frames) noexcept {
    frames.clear();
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
    const takt::Result<std::size_t> read{takt::read_file(path, takt::Span<std::uint8_t>{data.data(), data.size()})};
    if (!read.has_value()) {
        return read.status();
    }
    if (read.value() == 0U) {
        return takt::Status::kInvalidArgument;
    }
    return decode_animation(takt::Span<const std::uint8_t>{data.data(), read.value()}, frames);
}

}  // namespace letter
