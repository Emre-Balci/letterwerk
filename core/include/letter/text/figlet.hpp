/// @file figlet.hpp
/// @brief FIGlet fonts (.flf) that the user supplies, and banners drawn with them at full width.
///
/// The FIGlet font format (FIGfont version 2): a header line, comment lines, then the glyphs. letterwerk reads the
/// glyphs and draws them side by side at full width: it does not kern or smush (FIGlet's -W layout). No font is
/// shipped: fonts belong to their authors, and the user brings the ones they may use.

#ifndef LETTER_TEXT_FIGLET_HPP
#define LETTER_TEXT_FIGLET_HPP

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "letter/render/canvas.hpp"
#include "takt/core/status.hpp"

namespace letter {

/// Limits of a font, checked while loading.
inline constexpr std::uint32_t kMaxFigletHeight{64U};   ///< rows of a glyph
inline constexpr std::uint32_t kMaxFigletWidth{256U};   ///< code points in a row of a glyph
inline constexpr std::size_t kMaxFigletGlyphs{4096U};
inline constexpr std::size_t kMaxFigletFileBytes{std::size_t{4U} << 20U};

/// One glyph: its code point and its rows, each a sequence of code points (the hardblank already turned into a
/// space); all rows of a glyph have the same length after loading (shorter ones are padded with spaces on the right).
struct FigletGlyph final {
    char32_t code_point{0U};
    std::vector<std::u32string> rows{};
};

/// A loaded FIGlet font.
class FigletFont final {
public:
    FigletFont() noexcept = default;

    /// Parses the text of a .flf file (UTF-8; plain ASCII files are UTF-8 too).
    ///
    /// - Line ends are "\n" or "\r\n". The first line is the header: "flf2a" followed directly by the hardblank
    ///   character (any code point except space, '\r', '\n'), then, separated by spaces, height, baseline,
    ///   max_length, old_layout and comment_lines as decimal numbers (old_layout may be negative: "-1"); anything
    ///   after comment_lines is ignored. height must be 1 to kMaxFigletHeight; baseline 1 to height; the other
    ///   numbers are read but not used, except comment_lines: that many lines are skipped after the header.
    /// - Then the glyphs, each made of height lines: first the 95 required ones for U+0020 to U+007E in order, then,
    ///   if the file goes on, the 7 German ones for U+00C4, U+00D6, U+00DC, U+00E4, U+00F6, U+00FC, U+00DF in order,
    ///   then any number of code-tagged glyphs: a line that starts with the code (decimal, "0x" hexadecimal or "0"
    ///   octal, optionally negative; a negative code or one above U+10FFFF is read and skipped with its glyph), then
    ///   its height lines. Blank lines after the last glyph are ignored.
    /// - In a glyph line, the end mark is its last code point (after removing a trailing '\r'); it and every equal
    ///   code point right before it are removed ("@" and "@@" both end a line). Then each hardblank becomes a space.
    ///   A line longer than kMaxFigletWidth code points after that is an error. The rows of a glyph are padded with
    ///   spaces on the right to the length of its longest row.
    /// - A code point that appears twice keeps its first glyph.
    /// On error the font is empty.
    /// @return kOk; kInvalidArgument for malformed UTF-8, a bad header ("flf2a" missing, a missing or bad number,
    ///         height or baseline out of range), a file that ends inside the 95 required glyphs or inside a later
    ///         glyph, a bad code tag, or a line too long; kResourceLimit for more than kMaxFigletGlyphs glyphs or
    ///         text longer than kMaxFigletFileBytes.
    [[nodiscard]] takt::Status load(std::string_view text) noexcept;

    /// Reads the file @p path (UTF-8, also on Windows) with takt::file_size() and takt::read_file() and calls
    /// load() on its contents.
    /// @return kInvalidArgument for nullptr; kResourceLimit for a file larger than kMaxFigletFileBytes; the file
    ///         functions' errors (kNotFound, …); load()'s status.
    [[nodiscard]] takt::Status load_file(const char* path) noexcept;

    [[nodiscard]] bool empty() const noexcept {
        return glyphs_.empty();
    }

    /// @return the glyph height of the font; 0 when empty.
    [[nodiscard]] std::uint32_t height() const noexcept {
        return height_;
    }

    /// @return the glyph of @p code_point; nullptr if the font has none.
    [[nodiscard]] const FigletGlyph* find(char32_t code_point) const noexcept;

private:
    std::uint32_t height_{0U};
    std::vector<FigletGlyph> glyphs_{};
};

/// Draws @p text (UTF-8) with @p font into @p canvas, at full width: the glyphs of a line side by side with no gap
/// and no overlap. A code point the font lacks takes the glyph of '?' if the font has one, else nothing.
/// Lines of the text, separated by '\n' (a final '\n' adds no line), are stacked directly, height rows each. The
/// canvas is as wide as the widest line and height × lines tall; a line that ends up with no glyph still takes
/// its rows. Each code point of a glyph becomes a cell: a space is Cell{}, any other code point a cell with that
/// glyph and white foreground (255, 255, 255), no background. The canvas is at least 1 column wide.
/// @param[out] canvas the banner; empty on error.
/// @return kOk; kInvalidArgument for an empty font, empty text, malformed UTF-8 or a control character other than
///         '\n'; kResourceLimit if the canvas would be wider or taller than kMaxCanvasSide.
[[nodiscard]] takt::Status render_figlet(const FigletFont& font, std::string_view text, Canvas& canvas) noexcept;

}  // namespace letter

#endif  // LETTER_TEXT_FIGLET_HPP
