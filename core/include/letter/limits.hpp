/// @file limits.hpp
/// @brief The size limits of the library. Every decoder, and every function that allocates for data, checks its
/// sizes against them first, so that a malformed file or a bad option cannot ask for gigabytes.

#ifndef LETTER_LIMITS_HPP
#define LETTER_LIMITS_HPP

#include <cstdint>

namespace letter {

/// Largest width or height of a picture, in pixels.
inline constexpr std::uint32_t kMaxImageSide{32768U};

/// Largest number of pixels of a picture (width × height): 64 Mi pixels, 256 MiB as RGBA.
inline constexpr std::uint64_t kMaxImagePixels{std::uint64_t{1U} << 26U};

/// Largest picture file that load_image() reads, in bytes: 512 MiB.
inline constexpr std::uint64_t kMaxImageFileBytes{std::uint64_t{512U} << 20U};

/// Largest number of columns or rows of a canvas (the art), in character cells. 1024 × 1024 cells take 12 MiB;
/// the braille grid behind them (2 × 4 samples per cell) about 100 MiB.
inline constexpr std::uint32_t kMaxCanvasSide{1024U};

/// Largest width or height of a sample grid: a canvas side times the most samples per cell (4, braille).
inline constexpr std::uint32_t kMaxGridSide{kMaxCanvasSide * 4U};

}  // namespace letter

#endif  // LETTER_LIMITS_HPP
