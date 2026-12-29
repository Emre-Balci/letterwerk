/// @file png.hpp
/// @brief PNG encoding with stb_image_write (external/stb, third-party): the art saved as a picture.

#ifndef LETTER_CODEC_PNG_HPP
#define LETTER_CODEC_PNG_HPP

#include <cstdint>
#include <vector>

#include "letter/image/image.hpp"
#include "takt/core/status.hpp"

namespace letter {

/// Encodes @p image as an 8-bit RGBA PNG (colour type 6), with stbi_write_png_to_func() (stride width × 4 bytes).
/// The callback appends each piece that stb_image_write hands it to @p out. Decoding the result with
/// decode_stb() gives @p image back exactly.
/// @param[out] out the PNG file's bytes (cleared first); empty on error.
/// @return kOk; kInvalidArgument for an empty picture; kResourceLimit if stb_image_write fails (it fails only
///         when an allocation fails).
[[nodiscard]] takt::Status encode_png(const Image& image, std::vector<std::uint8_t>& out) noexcept;

/// encode_png(), then takt::write_file(@p path, the bytes, 0644 octal (0x1A4)): @p path is UTF-8, on Windows
/// too, and an existing file is replaced.
/// @return kOk; kInvalidArgument for nullptr or an empty picture; encode_png()'s status; write_file()'s status
///         (kNotFound for a missing directory, kPermissionDenied, …).
[[nodiscard]] takt::Status save_png(const char* path, const Image& image) noexcept;

}  // namespace letter

#endif  // LETTER_CODEC_PNG_HPP
