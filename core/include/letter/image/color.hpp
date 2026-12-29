/// @file color.hpp
/// @brief Colours with 8 bits per channel, and luma: how bright a colour looks.

#ifndef LETTER_IMAGE_COLOR_HPP
#define LETTER_IMAGE_COLOR_HPP

#include <cstdint>

namespace letter {

/// A colour without alpha: the colours of the art's cells and of the terminal palettes.
struct Rgb final {
    std::uint8_t r{0U};
    std::uint8_t g{0U};
    std::uint8_t b{0U};
};

[[nodiscard]] constexpr bool operator==(const Rgb lhs, const Rgb rhs) noexcept {
    return (lhs.r == rhs.r) && (lhs.g == rhs.g) && (lhs.b == rhs.b);
}

[[nodiscard]] constexpr bool operator!=(const Rgb lhs, const Rgb rhs) noexcept {
    return !(lhs == rhs);
}

/// A colour with alpha: the pixels of a decoded picture. Alpha 255 is opaque and 0 fully transparent; the
/// colour channels are not premultiplied by alpha.
struct Rgba final {
    std::uint8_t r{0U};
    std::uint8_t g{0U};
    std::uint8_t b{0U};
    std::uint8_t a{255U};
};

static_assert(sizeof(Rgb) == 3U, "Rgb is three bytes without padding");
static_assert(sizeof(Rgba) == 4U, "Rgba is four bytes without padding: a picture's pixels are plain RGBA8");

[[nodiscard]] constexpr bool operator==(const Rgba lhs, const Rgba rhs) noexcept {
    return (lhs.r == rhs.r) && (lhs.g == rhs.g) && (lhs.b == rhs.b) && (lhs.a == rhs.a);
}

[[nodiscard]] constexpr bool operator!=(const Rgba lhs, const Rgba rhs) noexcept {
    return !(lhs == rhs);
}

/// The weights of Rec. 709 luma (sRGB primaries), applied to the gamma-encoded channel values as they are.
inline constexpr double kLumaRed{0.2126};
inline constexpr double kLumaGreen{0.7152};
inline constexpr double kLumaBlue{0.0722};

/// @return the Rec. 709 luma of channel values in [0, 255]: (0.2126 r + 0.7152 g + 0.0722 b) / 255, computed
///         in double and clamped to [0, 1] (so that white is exactly 1 despite rounding).
[[nodiscard]] constexpr float luma(const double r, const double g, const double b) noexcept {
    double value{((kLumaRed * r) + (kLumaGreen * g) + (kLumaBlue * b)) / 255.0};
    if (value < 0.0) {
        value = 0.0;
    }
    if (value > 1.0) {
        value = 1.0;
    }
    return static_cast<float>(value);
}

/// @return luma() of @p color: 0 for black, 1 for white.
[[nodiscard]] constexpr float luma(const Rgb color) noexcept {
    return luma(static_cast<double>(color.r), static_cast<double>(color.g), static_cast<double>(color.b));
}

}  // namespace letter

#endif  // LETTER_IMAGE_COLOR_HPP
