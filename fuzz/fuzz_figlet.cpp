#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string_view>

#include "letter/render/canvas.hpp"
#include "letter/text/figlet.hpp"
#include "takt/core/status.hpp"

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size);

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    const std::string_view text{(size > 0U) ? reinterpret_cast<const char*>(data) : "", size};
    letter::FigletFont font{};
    const takt::Status status{font.load(text)};
    if (takt::is_ok(status) == font.empty()) {
        std::abort();  // a font exactly when the parser says so
    }
    if (!font.empty()) {
        letter::Canvas canvas{};
        const takt::Status drawn{letter::render_figlet(font, "A?z", canvas)};
        if (takt::is_ok(drawn) == canvas.empty()) {
            std::abort();
        }
    }
    return 0;
}
