#include "letter/render/ramp.hpp"

#include "letter/text/utf8.hpp"
#include "takt/core/assert.hpp"

namespace letter {

Ramp::Ramp() noexcept {
    // The first built-in ramp; its glyphs are all ASCII, one byte each.
    constexpr std::string_view kStandard{kRamps[0U].glyphs};
    for (std::size_t index{0U}; index < kStandard.size(); ++index) {
        glyphs_[index] = static_cast<char32_t>(static_cast<unsigned char>(kStandard[index]));
    }
    size_ = kStandard.size();
}

takt::Status Ramp::assign(const std::string_view text) noexcept {
    std::array<char32_t, kMaxGlyphs> glyphs{};
    std::size_t count{0U};
    std::size_t offset{0U};
    takt::Status status{takt::Status::kOk};
    // Each pass reads one code point (at least one byte) or stops, so there are at most text.size() passes.
    while (takt::is_ok(status) && (offset < text.size())) {
        const takt::Result<char32_t> glyph{next_code_point(text, offset)};
        if ((!glyph.has_value()) || is_control(glyph.value()) || (count == kMaxGlyphs)) {
            status = takt::Status::kInvalidArgument;
        } else {
            glyphs[count] = glyph.value();
            ++count;
        }
    }
    if (takt::is_ok(status) && (count < 2U)) {
        status = takt::Status::kInvalidArgument;
    }
    if (takt::is_ok(status)) {
        glyphs_ = glyphs;
        size_ = count;
    }
    return status;
}

char32_t Ramp::glyph(const std::size_t index) const noexcept {
    TAKT_ASSERT(index < size_);
    return glyphs_[index];
}

takt::Result<std::string_view> find_ramp(const std::string_view name) noexcept {
    takt::Result<std::string_view> result{takt::Result<std::string_view>::failure(takt::Status::kNotFound)};
    for (const NamedRamp& ramp : kRamps) {
        if (ramp.name == name) {
            result = takt::Result<std::string_view>::success(ramp.glyphs);
        }
    }
    return result;
}

}  // namespace letter
