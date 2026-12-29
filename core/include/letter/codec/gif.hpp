/// @file gif.hpp
/// @brief Animated GIF: every frame, decoded with stb_image (external/stb, third-party), after a walk through the
/// file's blocks that counts the frames without decoding them, so that a small file cannot ask for gigabytes.

#ifndef LETTER_CODEC_GIF_HPP
#define LETTER_CODEC_GIF_HPP

#include <cstdint>
#include <vector>

#include "letter/image/image.hpp"
#include "takt/containers/span.hpp"
#include "takt/core/status.hpp"

namespace letter {

/// Largest number of frames of an animation.
inline constexpr std::uint32_t kMaxAnimationFrames{1024U};

/// Largest number of pixels of all frames of an animation together (frames × width × height): 64 Mi pixels,
/// 256 MiB as RGBA, the same as one picture (kMaxImagePixels).
inline constexpr std::uint64_t kMaxAnimationPixels{std::uint64_t{1U} << 26U};

/// One frame of an animation: the whole picture as it is shown (stb_image composes each frame over the previous
/// ones as the GIF's disposal methods say), and how long it is shown.
struct AnimationFrame final {
    Image image{};
    std::uint32_t delay_ms{0U};  ///< as the file says; 0 when it says nothing (the player picks a delay)
};

/// What count_gif_frames() reads from a GIF's blocks.
struct GifLayout final {
    std::uint32_t width{0U};   ///< the logical screen width, bytes 6–7 (little-endian)
    std::uint32_t height{0U};  ///< the logical screen height, bytes 8–9 (little-endian)
    std::uint32_t frames{0U};  ///< the number of image descriptors (0x2C)
};

/// Walks the blocks of the GIF @p data and counts its frames, without decoding any picture data. Every read is
/// checked against the bytes that are left; each step of the walk consumes at least one byte, so the walk ends.
/// 1. At least 13 bytes, and the first six are "GIF87a" or "GIF89a"; else kInvalidArgument.
/// 2. The logical screen width and height are the little-endian 16-bit numbers at bytes 6 and 8. Byte 10 is the
///    packed field: if bit 7 is set, a global colour table of 3 × 2^((byte 10 & 7) + 1) bytes follows byte 12; it
///    must fit in @p data (kInvalidArgument if not). The blocks start after it (at byte 13 without it).
/// 3. The blocks, one after another, each starting with one byte:
///    - 0x3B, the trailer: the walk ends (what follows it is ignored).
///    - 0x21, an extension: a label byte, then data sub-blocks.
///    - 0x2C, an image descriptor: 9 more bytes (left, top, width, height: four 16-bit numbers; a packed byte); if
///      bit 7 of that packed byte is set, a local colour table of 3 × 2^((packed & 7) + 1) bytes; then one byte
///      (the LZW minimum code size); then data sub-blocks. It counts one frame; when the count would pass
///      kMaxAnimationFrames → kResourceLimit, at once.
///    - Data sub-blocks: a length byte n; n = 0 ends them; otherwise n bytes of data follow, then the next length
///      byte.
///    - Any other first byte → kInvalidArgument.
///    The end of @p data where a block would start ends the walk as a trailer does (many GIFs lack one); the end
///    of @p data inside a block (a missing byte, a sub-block longer than what is left) → kInvalidArgument.
/// 4. No frame → kInvalidArgument.
/// The sizes in the descriptors are not checked against the logical screen (decode_gif_animation() checks the
/// logical screen).
/// @param[out] layout the logical screen and the frame count; {} on error.
/// @return kOk, or the status of the first step that fails.
[[nodiscard]] takt::Status count_gif_frames(takt::Span<const std::uint8_t> data, GifLayout& layout) noexcept;

/// Decodes every frame of the GIF @p data with stb_image, into RGBA (the transparent index has alpha 0).
/// The steps, and the first that fails gives the status:
/// 1. @p data must not be empty → kInvalidArgument; more than 2147483647 bytes (stb_image takes an int length)
///    → kResourceLimit;
/// 2. count_gif_frames() → its status;
/// 3. check_image_size(layout.width, layout.height) → its status; then layout.frames × width × height (in 64-bit)
///    above kMaxAnimationPixels → kResourceLimit (so nothing large is allocated for a malformed file);
/// 4. stbi_load_gif_from_memory() with 4 channels; a null result → kInvalidArgument; its width, height and frame
///    count must equal layout.width, layout.height and layout.frames (kInvalidArgument if not). Its pixel buffer
///    and its delays are freed with stbi_image_free() on every path after this step;
/// 5. @p frames gets layout.frames frames: frame i is the width × height RGBA pixels at byte offset
///    i × width × height × 4 of stb_image's buffer, and its delay_ms is stb_image's delays[i] (milliseconds),
///    0 if that is negative or if stb_image gave no delays.
/// A still GIF gives one frame. stb_image keeps no state between calls, so different threads may call this at
/// the same time.
/// @param[out] frames the frames; empty on error.
/// @return kOk, or the status of the first step that fails.
[[nodiscard]] takt::Status decode_gif_animation(takt::Span<const std::uint8_t> data,
                                                std::vector<AnimationFrame>& frames) noexcept;

}  // namespace letter

#endif  // LETTER_CODEC_GIF_HPP
