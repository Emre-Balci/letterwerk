/// @file utf8.hpp
/// @brief UTF-8: writing a code point into text, and reading the code points of text.
///
/// The art's glyphs are Unicode code points (char32_t); ramps arrive as UTF-8, and every output is UTF-8.

#ifndef LETTER_TEXT_UTF8_HPP
#define LETTER_TEXT_UTF8_HPP

#include <cstddef>
#include <string>
#include <string_view>

#include "takt/core/status.hpp"

namespace letter {

/// The largest Unicode code point.
inline constexpr char32_t kMaxCodePoint{0x10FFFFU};

/// @return true if @p code_point is a Unicode scalar value: at most kMaxCodePoint and not a surrogate (U+D800 to
///         U+DFFF). Only scalar values have a UTF-8 encoding.
[[nodiscard]] constexpr bool is_scalar_value(const char32_t code_point) noexcept {
    return (code_point <= kMaxCodePoint) && ((code_point < 0xD800U) || (code_point > 0xDFFFU));
}

/// @return true for a C0 or C1 control character (U+0000 to U+001F, U+007F to U+009F), which is never a glyph.
[[nodiscard]] constexpr bool is_control(const char32_t code_point) noexcept {
    return (code_point < 0x20U) || ((code_point >= 0x7FU) && (code_point <= 0x9FU));
}

/// Appends the UTF-8 encoding of @p code_point (1 to 4 bytes) to @p text.
/// @return kOk; kInvalidArgument, with @p text unchanged, if @p code_point is not a scalar value.
[[nodiscard]] takt::Status append_utf8(char32_t code_point, std::string& text) noexcept;

/// Reads the code point whose encoding starts at text[offset], and moves @p offset past it.
/// @return the code point; kOutOfRange if offset >= text.size(); kInvalidArgument for a malformed sequence: a
///         continuation byte (0x80 to 0xBF) or 0xF8 to 0xFF as the first byte, a missing or wrong continuation
///         byte (also at the end of the text), an overlong encoding (e.g. C0 80), a surrogate, or a value above
///         U+10FFFF. On error @p offset is not moved.
[[nodiscard]] takt::Result<char32_t> next_code_point(std::string_view text, std::size_t& offset) noexcept;

/// @return the number of code points of @p text; kInvalidArgument if it is not valid UTF-8.
[[nodiscard]] takt::Result<std::size_t> code_point_count(std::string_view text) noexcept;

}  // namespace letter

#endif  // LETTER_TEXT_UTF8_HPP
