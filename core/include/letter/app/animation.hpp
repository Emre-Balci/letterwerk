/// @file animation.hpp
/// @brief Loading a picture file as an animation: every frame of a GIF, one frame of anything else. For front
/// ends that play animations (the tool's `--animate`, the GUI's preview).

#ifndef LETTER_APP_ANIMATION_HPP
#define LETTER_APP_ANIMATION_HPP

#include <cstdint>
#include <vector>

#include "letter/codec/gif.hpp"
#include "takt/containers/span.hpp"
#include "takt/core/status.hpp"

namespace letter {

/// The delay of a frame whose delay_ms is below kMinFrameDelayMs, as browsers show it: 100 ms.
inline constexpr std::uint32_t kDefaultFrameDelayMs{100U};

/// Frames shown shorter than this (10 ms; 0 included) are shown for kDefaultFrameDelayMs, as browsers do.
inline constexpr std::uint32_t kMinFrameDelayMs{10U};

/// @return how long a player shows a frame of @p delay_ms: kDefaultFrameDelayMs below kMinFrameDelayMs, else
///         @p delay_ms.
[[nodiscard]] constexpr std::uint32_t playback_delay_ms(const std::uint32_t delay_ms) noexcept {
    return (delay_ms < kMinFrameDelayMs) ? kDefaultFrameDelayMs : delay_ms;
}

/// Decodes @p data as frames: by detect_format() (app/convert.hpp), kGif → decode_gif_animation(); any other
/// format → decode_image() into one frame with delay_ms 0.
/// @param[out] frames the frames; empty on error.
/// @return the status of the decoder (kNotSupported for kUnknown, as decode_image()).
[[nodiscard]] takt::Status decode_animation(takt::Span<const std::uint8_t> data,
                                            std::vector<AnimationFrame>& frames) noexcept;

/// Reads the file @p path (UTF-8, on Windows too) as load_image() does (the same checks, in the same order, with
/// the same statuses: nullptr or an empty file → kInvalidArgument, above kMaxImageFileBytes → kResourceLimit,
/// file_size() and read_file() errors), then decode_animation() on the bytes that read_file() returned.
/// @param[out] frames the frames; empty on error.
/// @return kOk, or the first error.
[[nodiscard]] takt::Status load_animation(const char* path, std::vector<AnimationFrame>& frames) noexcept;

}  // namespace letter

#endif  // LETTER_APP_ANIMATION_HPP
