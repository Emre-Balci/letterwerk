#include <cstddef>
#include <cstdint>
#include <cstdlib>

#include "letter/codec/gif.hpp"
#include "takt/containers/span.hpp"
#include "takt/core/status.hpp"

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size);

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    letter::GifLayout layout{};
    const takt::Status status{letter::count_gif_frames(takt::Span<const std::uint8_t>{data, size}, layout)};
    if (takt::is_ok(status) != ((layout.frames > 0U) && (layout.frames <= letter::kMaxAnimationFrames))) {
        std::abort();  // frames exactly when the parser says so, and never too many
    }
    return 0;
}
