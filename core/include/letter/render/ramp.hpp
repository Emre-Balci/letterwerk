/// @file ramp.hpp
/// @brief Character ramps: the glyphs that stand for the levels of brightness.

#ifndef LETTER_RENDER_RAMP_HPP
#define LETTER_RENDER_RAMP_HPP

#include <array>
#include <cstddef>
#include <string_view>

#include "takt/core/status.hpp"

namespace letter {

/// A character ramp: glyphs ordered from the least ink (usually a space) to the most. On a dark terminal the
/// most ink looks brightest, so luminance 0 takes the first glyph and luminance 1 the last; for dark glyphs on a
/// light background, invert the luminance (Adjustments::invert).
class Ramp final {
public:
    /// The most glyphs of a ramp.
    static constexpr std::size_t kMaxGlyphs{256U};

    /// The standard ramp, " .:-=+*#%@".
    Ramp() noexcept;

    /// Sets the glyphs from the UTF-8 @p text, one glyph per code point, in order.
    /// @return kOk; kInvalidArgument, with the ramp unchanged, for malformed UTF-8, a control character, or fewer
    ///         than 2 or more than kMaxGlyphs code points.
    [[nodiscard]] takt::Status assign(std::string_view text) noexcept;

    /// @return the number of glyphs, at least 2.
    [[nodiscard]] std::size_t size() const noexcept {
        return size_;
    }

    /// @pre index < size()
    [[nodiscard]] char32_t glyph(std::size_t index) const noexcept;

private:
    std::array<char32_t, kMaxGlyphs> glyphs_{};
    std::size_t size_{0U};
};

/// A built-in ramp, for the tool's --ramp=<name>.
struct NamedRamp final {
    std::string_view name;
    std::string_view glyphs;   ///< UTF-8, least ink first
    std::string_view summary;  ///< one line for `letterwerk ramps`
};

/// The built-in ramps; the first is the default (Ramp's).
inline constexpr std::array<NamedRamp, 5U> kRamps{{
    {"standard", " .:-=+*#%@", "10 ASCII levels (the default)"},
    {"detailed", " .'`^\",:;Il!i><~+_-?][}{1)(|\\/tfjrxnuvczXYUJCLQ0OZmwqpdbkhao*#MW&8%B@$", "70 ASCII levels"},
    {"simple", " .oO@", "5 ASCII levels"},
    {"binary", " #", "2 levels: blank or full"},
    // U+2591 to U+2593 (light, medium and dark shade) and U+2588 (full block), written as UTF-8 bytes.
    {"blocks", " \xE2\x96\x91\xE2\x96\x92\xE2\x96\x93\xE2\x96\x88", "5 Unicode shades"},
}};

/// @return the glyphs (UTF-8) of the built-in ramp called @p name; kNotFound if there is none.
[[nodiscard]] takt::Result<std::string_view> find_ramp(std::string_view name) noexcept;

}  // namespace letter

#endif  // LETTER_RENDER_RAMP_HPP
