/// @file bmp.hpp
/// @brief Windows bitmaps (BMP): decoding the common uncompressed kinds, and encoding 24-bit BMP.

#ifndef LETTER_CODEC_BMP_HPP
#define LETTER_CODEC_BMP_HPP

#include <cstdint>
#include <vector>

#include "letter/image/image.hpp"
#include "takt/containers/span.hpp"
#include "takt/core/status.hpp"

namespace letter {

/// Decodes a Windows bitmap. Every number in the file is little-endian; offsets below are from the start of the
/// data (the file header) or of the info header, as said. Compute every offset, size and product in
/// std::uint64_t (or std::int64_t), so that no field of the file can overflow them.
///
/// The layout:
/// - File header, 14 bytes: "BM", the file size (not checked), 4 reserved bytes, and at offset 10 the 32-bit
///   offset of the pixel data (bfOffBits).
/// - Info header at offset 14; its first 32-bit field is its size: 40 (BITMAPINFOHEADER), 52 or 56 (V2, V3), 108
///   (V4) or 124 (V5). From it (offsets in the info header): 4 width and 8 height (int32: read 32 bits and take
///   them as two's complement in std::int64_t; never negate an int32), 12 planes (uint16), 14 bits per pixel
///   (uint16), 16 compression (uint32), 32 colours used (uint32); headers of 52 bytes or more have the red,
///   green and blue masks at 40, 44, 48; headers of 56 or more the alpha mask at 52.
/// - height positive: the rows are stored from the bottom up; negative: from the top down; |height| rows.
/// - Each row is padded to a multiple of 4 bytes: ((width × bits per pixel + 31) / 32) × 4 bytes.
/// - Kinds: 1, 4 and 8 bits with BI_RGB (0) use the palette; 24 bits with BI_RGB are blue, green, red; 16 and 32
///   bits with BI_RGB or BI_BITFIELDS (3) use masks.
/// - Masks: for BI_RGB, 16 bits use red 0x7C00, green 0x03E0, blue 0x001F (5-5-5) and 32 bits use 0x00FF0000,
///   0x0000FF00, 0x000000FF with no alpha (the fourth byte is ignored). For BI_BITFIELDS the masks come from the
///   info header, or, for a 40-byte header, from the 12 bytes right after it (red, green, blue). With shift = the
///   number of trailing zero bits of a non-zero mask (counted with a loop of at most 32 steps, not a compiler
///   built-in, which MSVC lacks) and max = mask >> shift, a channel's value v = (pixel & mask) >> shift becomes
///   (v × 255 + max / 2) / max, computed in std::uint64_t (a mask may have 32 bits, and v × 255 then needs 40).
///   A zero colour mask gives 0; alpha is 255 unless the alpha mask (BI_BITFIELDS with a header of 56 bytes or
///   more) is non-zero. Masks that the kind does not use (BI_RGB, or the alpha mask of a 52-byte header) are not
///   looked at.
/// - Palette (1, 4 and 8 bits): it starts right after the info header. "colours used" entries, or 2^bits if that
///   field is 0, of 4 bytes each: blue, green, red, unused. Some writers leave entries out, so the palette holds
///   min(entries, (bfOffBits − palette start) / 4) entries. Pixels of 1 and 4 bits are packed from the most
///   significant bit of each byte.
///
/// The checks, in this order; the first that fails gives the status:
/// 1. at least 18 bytes (the file header and the info header's size), starting with "BM" → kInvalidArgument;
/// 2. the info header's size is 40, 52, 56, 108 or 124 → kNotSupported otherwise (12 and 64 are OS/2 headers);
/// 3. the info header lies inside the data → kInvalidArgument;
/// 4. planes 1, width at least 1, height not 0 → kInvalidArgument;
/// 5. the bits per pixel and compression are a kind above → kNotSupported (RLE, JPEG, PNG,
///    BI_ALPHABITFIELDS, 2 or 64 bits, …);
/// 6. check_image_size(width, |height|) → its status;
/// 7. BI_BITFIELDS: the masks lie inside the data and each non-zero mask is one run of consecutive set bits
///    → kInvalidArgument;
/// 8. a palette kind: "colours used" is at most 2^bits, and bfOffBits is at least the palette start →
///    kInvalidArgument;
/// 9. bfOffBits is at least the end of the info header (and of the 12 mask bytes when they follow it), and all
///    rows, padding included, lie inside the data from bfOffBits on → kInvalidArgument;
/// 10. while decoding: a palette index at or above the number of entries → kInvalidArgument.
///
/// @param[out] image the picture; empty on error.
/// @return kOk, or the status of the first check that fails.
[[nodiscard]] takt::Status decode_bmp(takt::Span<const std::uint8_t> data, Image& image) noexcept;

/// Appends @p image to @p out as a 24-bit BMP: a 14-byte file header ("BM", the file size, 0, bfOffBits = 54), a
/// 40-byte BITMAPINFOHEADER (width, positive height, 1 plane, 24 bits, BI_RGB, the size of the pixel data,
/// 2835 pixels per metre both ways (72 dpi), 0 colours used, 0 important), then the rows from the bottom up,
/// each blue, green, red per pixel and padded with zero bytes to a multiple of 4. Alpha is dropped. Nothing is
/// appended for an empty picture.
void encode_bmp(const Image& image, std::vector<std::uint8_t>& out) noexcept;

}  // namespace letter

#endif  // LETTER_CODEC_BMP_HPP
