/// @file image.hpp
/// @brief A decoded picture: width × height pixels of 8-bit RGBA.

#ifndef LETTER_IMAGE_IMAGE_HPP
#define LETTER_IMAGE_IMAGE_HPP

#include <cstdint>
#include <vector>

#include "letter/image/color.hpp"
#include "takt/containers/span.hpp"
#include "takt/core/status.hpp"

namespace letter {

/// @return kOk if a picture of @p width × @p height pixels is allowed: both sides at least 1 and at most
///         kMaxImageSide, and width × height at most kMaxImagePixels; kInvalidArgument if a side is 0;
///         kResourceLimit if a limit is exceeded. Decoders call it with the size from a file's header before
///         they allocate anything.
[[nodiscard]] takt::Status check_image_size(std::uint64_t width, std::uint64_t height) noexcept;

/// A picture: rows from the top, pixels from the left, one Rgba each. The pixels are on the heap (their number
/// comes from the data, AGENTS.md "Rules"); copying a picture copies them.
class Image final {
public:
    Image() noexcept = default;

    /// Makes the picture @p width × @p height pixels, all @p fill.
    /// @return check_image_size()'s status; on error the picture is empty.
    [[nodiscard]] takt::Status reset(std::uint32_t width, std::uint32_t height, Rgba fill) noexcept;

    /// Makes the picture empty (0 × 0).
    void clear() noexcept;

    [[nodiscard]] std::uint32_t width() const noexcept {
        return width_;
    }

    [[nodiscard]] std::uint32_t height() const noexcept {
        return height_;
    }

    /// @return true for a 0 × 0 picture.
    [[nodiscard]] bool empty() const noexcept {
        return pixels_.empty();
    }

    /// @pre x < width() and y < height()
    [[nodiscard]] Rgba pixel(std::uint32_t x, std::uint32_t y) const noexcept;

    /// @pre x < width() and y < height()
    void set_pixel(std::uint32_t x, std::uint32_t y, Rgba color) noexcept;

    /// All pixels, row by row from the top: width() × height() of them (none for an empty picture), as plain
    /// RGBA8 bytes in memory. For decoders that fill whole rows and for a GUI that uploads a texture.
    [[nodiscard]] takt::Span<const Rgba> pixels() const noexcept {
        return takt::Span<const Rgba>{pixels_.data(), pixels_.size()};
    }

    [[nodiscard]] takt::Span<Rgba> pixels() noexcept {
        return takt::Span<Rgba>{pixels_.data(), pixels_.size()};
    }

private:
    std::uint32_t width_{0U};
    std::uint32_t height_{0U};
    std::vector<Rgba> pixels_{};
};

/// @return true if both pictures have the same size and the same pixels.
[[nodiscard]] bool operator==(const Image& lhs, const Image& rhs) noexcept;

[[nodiscard]] bool operator!=(const Image& lhs, const Image& rhs) noexcept;

}  // namespace letter

#endif  // LETTER_IMAGE_IMAGE_HPP
