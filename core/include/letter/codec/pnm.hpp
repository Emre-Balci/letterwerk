/// @file pnm.hpp
/// @brief Netpbm pictures (PBM, PGM, PPM): decoding all six kinds, and encoding binary PPM.

#ifndef LETTER_CODEC_PNM_HPP
#define LETTER_CODEC_PNM_HPP

#include <cstdint>
#include <vector>

#include "letter/image/image.hpp"
#include "takt/containers/span.hpp"
#include "takt/core/status.hpp"

namespace letter {

/// Decodes a Netpbm picture: P1 (PBM, text), P2 (PGM, text), P3 (PPM, text), P4 (PBM, binary), P5 (PGM, binary)
/// or P6 (PPM, binary).
///
/// - Header: the magic number ("P1" to "P6"), then width, height and, except for PBM, maxval. Between and after
///   the tokens comes whitespace (space, \t, \n, \v, \f, \r); a '#' starts a comment that runs to the end of its
///   line ('\n' or '\r') and counts as whitespace. The magic number must be followed by whitespace or a comment.
/// - A number is a run of decimal digits, read one digit at a time into a std::uint64_t; as soon as its value is
///   above 4294967295 the data is malformed, so no count of digits can wrap. Leading zeros are allowed
///   ("0003" is 3). A number ends at whitespace, at a '#' or at the end of the data; any other byte right after
///   its digits is malformed ("12x"), also after a sample of a text raster.
/// - width and height go through check_image_size() before anything is allocated; maxval is 1 to 65535.
/// - Binary rasters (P4, P5, P6) start right after exactly one whitespace byte that follows the last header
///   number (no comment may come between). P4: each row is ceil(width / 8) bytes, most significant bit first,
///   unused low bits of a row's last byte are ignored. P5, P6: one byte per sample if maxval < 256, else two,
///   most significant byte first. P6 has three samples per pixel (r, g, b).
/// - Text rasters (P2, P3): numbers as above, separated by whitespace and comments. P1: each sample is the single
///   byte '0' or '1' and needs no whitespace before the next one ("0110" is four samples); whitespace and comments
///   may still come between samples.
/// - A sample s becomes the 8-bit value (s × 255 + maxval / 2) / maxval (unsigned integer arithmetic, maxval / 2
///   rounded down); PGM sets r = g = b. In PBM, 1 is black (0, 0, 0) and 0 is white (255, 255, 255). Alpha is 255.
/// - Only the first picture of the data is read: anything after its raster is ignored.
/// - The checks happen in the order the bytes are read, and the first that fails gives the status: the magic
///   number, width, height, check_image_size(width, height), maxval, the whitespace byte before a binary raster,
///   the raster. So "P5 40000 1 0\n" is kResourceLimit (the size fails before maxval is read).
///
/// @param[out] image the picture; empty on error.
/// @return kOk; kNotSupported for "P7" (PAM); kInvalidArgument for empty or malformed data: another magic number,
///         a missing or malformed number or one above 4294967295, maxval 0 or above 65535, a sample above maxval
///         (or not '0'/'1' in P1), a raster with fewer samples or bytes than the size needs;
///         check_image_size()'s status for a bad size.
[[nodiscard]] takt::Status decode_pnm(takt::Span<const std::uint8_t> data, Image& image) noexcept;

/// Appends @p image to @p out as a binary PPM: the header "P6\n<width> <height>\n255\n" (decimal numbers), then
/// r, g, b of each pixel, rows from the top. Alpha is dropped. Nothing is appended for an empty picture.
void encode_ppm(const Image& image, std::vector<std::uint8_t>& out) noexcept;

}  // namespace letter

#endif  // LETTER_CODEC_PNM_HPP
