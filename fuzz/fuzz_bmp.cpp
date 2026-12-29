#include <cstddef>
#include <cstdint>
#include <cstdlib>

#include "letter/codec/bmp.hpp"
#include "letter/image/image.hpp"
#include "takt/containers/span.hpp"
#include "takt/core/status.hpp"

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size);

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    letter::Image image{};
    const takt::Status status{letter::decode_bmp(takt::Span<const std::uint8_t>{data, size}, image)};
    if (takt::is_ok(status) == image.empty()) {
        std::abort();  // a picture exactly when the decoder says so
    }
    return 0;
}
