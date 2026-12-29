/// @file banner.hpp
/// @brief Text banners: text drawn in large letters with a built-in 5 × 7 bitmap font, drawn for this project.

#ifndef LETTER_TEXT_BANNER_HPP
#define LETTER_TEXT_BANNER_HPP

#include <array>
#include <cstdint>
#include <string_view>

#include "letter/render/canvas.hpp"
#include "takt/core/status.hpp"

namespace letter {

/// The size of a letter of the built-in font, in pixels.
inline constexpr std::uint32_t kFontWidth{5U};
inline constexpr std::uint32_t kFontHeight{7U};

/// The pixels of one letter: kFontHeight rows from the top; in each row bit 4 is the leftmost pixel and bit 0 the
/// rightmost (bits 5 to 7 are 0).
using GlyphRows = std::array<std::uint8_t, kFontHeight>;

/// @return the letter of @p code_point in the built-in font: the printable ASCII characters U+0020 to U+007E
///         each have their own; every other code point gets the letter of '?'. The space is empty. Each letter
///         keeps a blank pixel column on its right where its shape allows, and every letter is distinct from
///         every other (the font is drawn for this project, not copied from another font).
[[nodiscard]] GlyphRows font_glyph(char32_t code_point) noexcept;

/// How render_banner() draws.
struct BannerOptions final {
    char32_t ink{U'#'};          ///< the glyph of a pixel that is on (kBannerFull mode); a scalar value, not a control
    std::uint32_t spacing{1U};   ///< blank columns between two letters, 0 to 8
    bool compact{false};         ///< two pixel rows per cell with half blocks: '▀', '▄', '█' (ink is not used)
};

/// Draws @p text (UTF-8) as a banner into @p canvas.
/// - The text may hold several lines separated by '\n' (a final '\n' adds no line). Each line is drawn letter by
///   letter with font_glyph(), left-aligned, with options.spacing blank columns between letters; lines are
///   separated by one blank row of cells. The canvas is as wide as the widest line (n letters: n × kFontWidth +
///   (n − 1) × spacing columns) and as tall as all lines: kFontHeight rows per line plus the blank rows, or, when
///   compact, ceil(kFontHeight / 2) = 4 rows per line (the eighth pixel row is blank) plus the blank rows.
/// - Not compact: a pixel that is on is a cell with glyph options.ink, white foreground (255, 255, 255), no
///   background; every other cell is Cell{}.
/// - Compact: cell row r of a line holds pixel rows 2r and 2r + 1: both on → '█' (U+2588), upper only → '▀'
///   (U+2580), lower only → '▄' (U+2584), neither → Cell{}; foreground white, no background.
/// - An empty line (between two '\n') is drawn as a line of no letters: blank rows only, as tall as a line.
/// @param[out] canvas the banner; empty on error.
/// @return kOk; kInvalidArgument for empty text or text of empty lines only (e.g. "\n": the canvas would have no
///         column), malformed UTF-8, a control character other than '\n', an ink that
///         is not a scalar value or is a control character, or spacing above 8; kResourceLimit if the canvas would
///         be wider or taller than kMaxCanvasSide (Canvas::reset()'s status).
[[nodiscard]] takt::Status render_banner(std::string_view text, const BannerOptions& options,
                                           Canvas& canvas) noexcept;

}  // namespace letter

#endif  // LETTER_TEXT_BANNER_HPP
