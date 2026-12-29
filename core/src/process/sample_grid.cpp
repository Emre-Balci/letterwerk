#include "letter/process/sample_grid.hpp"

#include <cstddef>

#include "letter/limits.hpp"
#include "takt/core/assert.hpp"

namespace letter {

takt::Status SampleGrid::reset(const std::uint32_t width, const std::uint32_t height) noexcept {
    takt::Status status{takt::Status::kOk};
    if ((width == 0U) || (height == 0U)) {
        status = takt::Status::kInvalidArgument;
    } else if ((width > kMaxGridSide) || (height > kMaxGridSide)) {
        status = takt::Status::kResourceLimit;
    }
    if (takt::is_ok(status)) {
        width_ = width;
        height_ = height;
        samples_.assign(static_cast<std::size_t>(width) * height, Sample{});
    } else {
        clear();
    }
    return status;
}

void SampleGrid::clear() noexcept {
    width_ = 0U;
    height_ = 0U;
    samples_ = std::vector<Sample>{};
}

const Sample& SampleGrid::at(const std::uint32_t x, const std::uint32_t y) const noexcept {
    TAKT_ASSERT((x < width_) && (y < height_));
    return samples_[(static_cast<std::size_t>(y) * width_) + x];
}

Sample& SampleGrid::at(const std::uint32_t x, const std::uint32_t y) noexcept {
    TAKT_ASSERT((x < width_) && (y < height_));
    return samples_[(static_cast<std::size_t>(y) * width_) + x];
}

}  // namespace letter
