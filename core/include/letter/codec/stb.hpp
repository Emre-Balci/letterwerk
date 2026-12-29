/// @file stb.hpp
/// @brief PNG, JPEG and GIF, decoded with stb_image (external/stb, third-party).

#ifndef LETTER_CODEC_STB_HPP
#define LETTER_CODEC_STB_HPP

#include <cstdint>

#include "letter/image/image.hpp"
#include "takt/containers/span.hpp"
#include "takt/core/status.hpp"

namespace letter {

/// Decodes a PNG (every colour type and bit depth; 16-bit samples become 8-bit), a JPEG (baseline and
/// progressive; not arithmetic-coded or 12-bit) or the first frame of a GIF with stb_image, into RGBA.
/// Transparency is kept: PNG's alpha channel and tRNS, GIF's transparent index (alpha 0); JPEG is opaque.
///
/// The steps, and the first that fails gives the status:
/// 1. @p data must not be empty → kInvalidArgument; more than 2147483647 bytes (stb_image takes an int length)
///    → kResourceLimit;
/// 2. stbi_info_from_memory() reads the size without decoding; if it fails (not a picture stb_image knows, or a
///    broken header) → kInvalidArgument;
/// 3. check_image_size(width, height) → its status (so a header that claims a huge picture allocates nothing);
/// 4. stbi_load_from_memory() with 4 channels (RGBA); a failure (a damaged or truncated body) → kInvalidArgument;
///    otherwise the width and height it returns must equal those of step 2 (kInvalidArgument if not);
/// 5. the RGBA bytes are copied into @p image (Image::reset() then Image::pixels()), and the buffer of
///    stb_image is freed with stbi_image_free() on every path after step 4.
///
/// stb_image allocates with malloc and may decode slowly on huge pictures, as any decoder; it keeps no state
/// between calls, so different threads may call this at the same time.
/// @param[out] image the picture; empty on error.
/// @return kOk, or the status of the first step that fails.
[[nodiscard]] takt::Status decode_stb(takt::Span<const std::uint8_t> data, Image& image) noexcept;

}  // namespace letter

#endif  // LETTER_CODEC_STB_HPP
