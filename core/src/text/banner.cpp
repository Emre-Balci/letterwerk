// The built-in 5 × 7 font of text banners, and render_banner() as letter/text/banner.hpp specifies.
#include "letter/text/banner.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "letter/image/color.hpp"
#include "letter/limits.hpp"
#include "letter/text/utf8.hpp"

namespace letter {

namespace {

constexpr std::uint32_t kFirstPrintable{0x20U};
constexpr std::uint32_t kLastPrintable{0x7EU};
constexpr std::size_t kGlyphCount{(kLastPrintable - kFirstPrintable) + 1U};
constexpr std::uint32_t kMaxSpacing{8U};
constexpr std::uint32_t kLineGap{1U};
constexpr std::uint32_t kCompactRows{(kFontHeight + 1U) / 2U};  // ceil(7 / 2)
constexpr char32_t kNewline{U'\n'};
constexpr Rgb kWhite{255U, 255U, 255U};

/// The hand-drawn font: U+0020 to U+007E, in that order. Each row's bit 4 is its leftmost pixel.
constexpr std::array<GlyphRows, kGlyphCount> kFont{
    // ' '
    GlyphRows{0b00000U, 0b00000U, 0b00000U, 0b00000U, 0b00000U, 0b00000U, 0b00000U},
    // '!'
    GlyphRows{0b00100U, 0b00100U, 0b00100U, 0b00100U, 0b00100U, 0b00000U, 0b00100U},
    // '"'
    GlyphRows{0b01010U, 0b01010U, 0b00000U, 0b00000U, 0b00000U, 0b00000U, 0b00000U},
    // '#'
    GlyphRows{0b01010U, 0b01010U, 0b11111U, 0b01010U, 0b11111U, 0b01010U, 0b01010U},
    // '$'
    GlyphRows{0b00100U, 0b01111U, 0b10100U, 0b01110U, 0b00101U, 0b11110U, 0b00100U},
    // '%'
    GlyphRows{0b11000U, 0b11001U, 0b00010U, 0b00100U, 0b01000U, 0b10011U, 0b00011U},
    // '&'
    GlyphRows{0b01100U, 0b10010U, 0b10100U, 0b01000U, 0b10101U, 0b10010U, 0b01101U},
    // "'"
    GlyphRows{0b00100U, 0b00100U, 0b00000U, 0b00000U, 0b00000U, 0b00000U, 0b00000U},
    // '('
    GlyphRows{0b00010U, 0b00100U, 0b01000U, 0b01000U, 0b01000U, 0b00100U, 0b00010U},
    // ')'
    GlyphRows{0b01000U, 0b00100U, 0b00010U, 0b00010U, 0b00010U, 0b00100U, 0b01000U},
    // '*'
    GlyphRows{0b00000U, 0b10101U, 0b01110U, 0b11111U, 0b01110U, 0b10101U, 0b00000U},
    // '+'
    GlyphRows{0b00000U, 0b00100U, 0b00100U, 0b11111U, 0b00100U, 0b00100U, 0b00000U},
    // ','
    GlyphRows{0b00000U, 0b00000U, 0b00000U, 0b00000U, 0b00100U, 0b00100U, 0b01000U},
    // '-'
    GlyphRows{0b00000U, 0b00000U, 0b00000U, 0b11111U, 0b00000U, 0b00000U, 0b00000U},
    // '.'
    GlyphRows{0b00000U, 0b00000U, 0b00000U, 0b00000U, 0b00000U, 0b00100U, 0b00100U},
    // '/'
    GlyphRows{0b00001U, 0b00010U, 0b00010U, 0b00100U, 0b01000U, 0b01000U, 0b10000U},
    // '0'
    GlyphRows{0b01110U, 0b10001U, 0b10011U, 0b10101U, 0b11001U, 0b10001U, 0b01110U},
    // '1'
    GlyphRows{0b00100U, 0b01100U, 0b00100U, 0b00100U, 0b00100U, 0b00100U, 0b01110U},
    // '2'
    GlyphRows{0b01110U, 0b10001U, 0b00001U, 0b00010U, 0b00100U, 0b01000U, 0b11111U},
    // '3'
    GlyphRows{0b11110U, 0b00001U, 0b00001U, 0b01110U, 0b00001U, 0b00001U, 0b11110U},
    // '4'
    GlyphRows{0b00010U, 0b00110U, 0b01010U, 0b10010U, 0b11111U, 0b00010U, 0b00010U},
    // '5'
    GlyphRows{0b11111U, 0b10000U, 0b10000U, 0b11110U, 0b00001U, 0b00001U, 0b11110U},
    // '6'
    GlyphRows{0b01110U, 0b10000U, 0b10000U, 0b11110U, 0b10001U, 0b10001U, 0b01110U},
    // '7'
    GlyphRows{0b11111U, 0b00001U, 0b00010U, 0b00100U, 0b01000U, 0b01000U, 0b01000U},
    // '8'
    GlyphRows{0b01110U, 0b10001U, 0b10001U, 0b01110U, 0b10001U, 0b10001U, 0b01110U},
    // '9'
    GlyphRows{0b01110U, 0b10001U, 0b10001U, 0b01111U, 0b00001U, 0b00001U, 0b01110U},
    // ':'
    GlyphRows{0b00000U, 0b00100U, 0b00100U, 0b00000U, 0b00100U, 0b00100U, 0b00000U},
    // ';'
    GlyphRows{0b00000U, 0b00100U, 0b00100U, 0b00000U, 0b00100U, 0b00100U, 0b01000U},
    // '<'
    GlyphRows{0b00010U, 0b00100U, 0b01000U, 0b10000U, 0b01000U, 0b00100U, 0b00010U},
    // '='
    GlyphRows{0b00000U, 0b00000U, 0b11111U, 0b00000U, 0b11111U, 0b00000U, 0b00000U},
    // '>'
    GlyphRows{0b01000U, 0b00100U, 0b00010U, 0b00001U, 0b00010U, 0b00100U, 0b01000U},
    // '?'
    GlyphRows{0b01110U, 0b10001U, 0b00001U, 0b00010U, 0b00100U, 0b00000U, 0b00100U},
    // '@'
    GlyphRows{0b01110U, 0b10001U, 0b10111U, 0b10101U, 0b10111U, 0b10000U, 0b01110U},
    // 'A'
    GlyphRows{0b01110U, 0b10001U, 0b10001U, 0b11111U, 0b10001U, 0b10001U, 0b10001U},
    // 'B'
    GlyphRows{0b11110U, 0b10001U, 0b10001U, 0b11110U, 0b10001U, 0b10001U, 0b11110U},
    // 'C'
    GlyphRows{0b01111U, 0b10000U, 0b10000U, 0b10000U, 0b10000U, 0b10000U, 0b01111U},
    // 'D'
    GlyphRows{0b11110U, 0b10001U, 0b10001U, 0b10001U, 0b10001U, 0b10001U, 0b11110U},
    // 'E'
    GlyphRows{0b11111U, 0b10000U, 0b10000U, 0b11110U, 0b10000U, 0b10000U, 0b11111U},
    // 'F'
    GlyphRows{0b11111U, 0b10000U, 0b10000U, 0b11110U, 0b10000U, 0b10000U, 0b10000U},
    // 'G'
    GlyphRows{0b01111U, 0b10000U, 0b10000U, 0b10111U, 0b10001U, 0b10001U, 0b01110U},
    // 'H'
    GlyphRows{0b10001U, 0b10001U, 0b10001U, 0b11111U, 0b10001U, 0b10001U, 0b10001U},
    // 'I'
    GlyphRows{0b11111U, 0b00100U, 0b00100U, 0b00100U, 0b00100U, 0b00100U, 0b11111U},
    // 'J'
    GlyphRows{0b00111U, 0b00010U, 0b00010U, 0b00010U, 0b00010U, 0b10010U, 0b01100U},
    // 'K'
    GlyphRows{0b10001U, 0b10010U, 0b10100U, 0b11000U, 0b10100U, 0b10010U, 0b10001U},
    // 'L'
    GlyphRows{0b10000U, 0b10000U, 0b10000U, 0b10000U, 0b10000U, 0b10000U, 0b11111U},
    // 'M'
    GlyphRows{0b10001U, 0b11011U, 0b10101U, 0b10101U, 0b10001U, 0b10001U, 0b10001U},
    // 'N'
    GlyphRows{0b10001U, 0b11001U, 0b10101U, 0b10011U, 0b10001U, 0b10001U, 0b10001U},
    // 'O'
    GlyphRows{0b01110U, 0b10001U, 0b10001U, 0b10001U, 0b10001U, 0b10001U, 0b01110U},
    // 'P'
    GlyphRows{0b11110U, 0b10001U, 0b10001U, 0b11110U, 0b10000U, 0b10000U, 0b10000U},
    // 'Q'
    GlyphRows{0b01110U, 0b10001U, 0b10001U, 0b10001U, 0b10101U, 0b10010U, 0b01101U},
    // 'R'
    GlyphRows{0b11110U, 0b10001U, 0b10001U, 0b11110U, 0b10100U, 0b10010U, 0b10001U},
    // 'S'
    GlyphRows{0b01111U, 0b10000U, 0b10000U, 0b01110U, 0b00001U, 0b00001U, 0b11110U},
    // 'T'
    GlyphRows{0b11111U, 0b00100U, 0b00100U, 0b00100U, 0b00100U, 0b00100U, 0b00100U},
    // 'U'
    GlyphRows{0b10001U, 0b10001U, 0b10001U, 0b10001U, 0b10001U, 0b10001U, 0b01110U},
    // 'V'
    GlyphRows{0b10001U, 0b10001U, 0b10001U, 0b10001U, 0b10001U, 0b01010U, 0b00100U},
    // 'W'
    GlyphRows{0b10001U, 0b10001U, 0b10001U, 0b10101U, 0b10101U, 0b10101U, 0b01010U},
    // 'X'
    GlyphRows{0b10001U, 0b10001U, 0b01010U, 0b00100U, 0b01010U, 0b10001U, 0b10001U},
    // 'Y'
    GlyphRows{0b10001U, 0b10001U, 0b01010U, 0b00100U, 0b00100U, 0b00100U, 0b00100U},
    // 'Z'
    GlyphRows{0b11111U, 0b00001U, 0b00010U, 0b00100U, 0b01000U, 0b10000U, 0b11111U},
    // '['
    GlyphRows{0b01110U, 0b01000U, 0b01000U, 0b01000U, 0b01000U, 0b01000U, 0b01110U},
    // '\\'
    GlyphRows{0b10000U, 0b01000U, 0b01000U, 0b00100U, 0b00010U, 0b00010U, 0b00001U},
    // ']'
    GlyphRows{0b01110U, 0b00010U, 0b00010U, 0b00010U, 0b00010U, 0b00010U, 0b01110U},
    // '^'
    GlyphRows{0b00100U, 0b01010U, 0b10001U, 0b00000U, 0b00000U, 0b00000U, 0b00000U},
    // '_'
    GlyphRows{0b00000U, 0b00000U, 0b00000U, 0b00000U, 0b00000U, 0b00000U, 0b11111U},
    // '`'
    GlyphRows{0b01000U, 0b00100U, 0b00000U, 0b00000U, 0b00000U, 0b00000U, 0b00000U},
    // 'a'
    GlyphRows{0b00000U, 0b00000U, 0b01110U, 0b00001U, 0b01111U, 0b10001U, 0b01111U},
    // 'b'
    GlyphRows{0b10000U, 0b10000U, 0b11110U, 0b10001U, 0b10001U, 0b10001U, 0b11110U},
    // 'c'
    GlyphRows{0b00000U, 0b00000U, 0b01111U, 0b10000U, 0b10000U, 0b10000U, 0b01111U},
    // 'd'
    GlyphRows{0b00001U, 0b00001U, 0b01111U, 0b10001U, 0b10001U, 0b10001U, 0b01111U},
    // 'e'
    GlyphRows{0b00000U, 0b00000U, 0b01110U, 0b10001U, 0b11111U, 0b10000U, 0b01110U},
    // 'f'
    GlyphRows{0b00110U, 0b01000U, 0b11110U, 0b01000U, 0b01000U, 0b01000U, 0b01000U},
    // 'g'
    GlyphRows{0b00000U, 0b00000U, 0b01111U, 0b10001U, 0b01111U, 0b00001U, 0b01110U},
    // 'h'
    GlyphRows{0b10000U, 0b10000U, 0b11110U, 0b10001U, 0b10001U, 0b10001U, 0b10001U},
    // 'i'
    GlyphRows{0b00100U, 0b00000U, 0b00100U, 0b00100U, 0b00100U, 0b00100U, 0b00100U},
    // 'j'
    GlyphRows{0b00100U, 0b00000U, 0b00100U, 0b00100U, 0b00100U, 0b00100U, 0b11000U},
    // 'k'
    GlyphRows{0b10000U, 0b10000U, 0b10010U, 0b10100U, 0b11000U, 0b10100U, 0b10010U},
    // 'l'
    GlyphRows{0b00100U, 0b00100U, 0b00100U, 0b00100U, 0b00100U, 0b00100U, 0b01100U},
    // 'm'
    GlyphRows{0b00000U, 0b00000U, 0b11011U, 0b10101U, 0b10101U, 0b10101U, 0b10101U},
    // 'n'
    GlyphRows{0b00000U, 0b00000U, 0b11110U, 0b10001U, 0b10001U, 0b10001U, 0b10001U},
    // 'o'
    GlyphRows{0b00000U, 0b00000U, 0b01110U, 0b10001U, 0b10001U, 0b10001U, 0b01110U},
    // 'p'
    GlyphRows{0b00000U, 0b00000U, 0b11110U, 0b10001U, 0b10001U, 0b11110U, 0b10000U},
    // 'q'
    GlyphRows{0b00000U, 0b00000U, 0b01111U, 0b10001U, 0b10001U, 0b01111U, 0b00001U},
    // 'r'
    GlyphRows{0b00000U, 0b00000U, 0b10110U, 0b11001U, 0b10000U, 0b10000U, 0b10000U},
    // 's'
    GlyphRows{0b00000U, 0b00000U, 0b01111U, 0b10000U, 0b01110U, 0b00001U, 0b11110U},
    // 't'
    GlyphRows{0b00100U, 0b00100U, 0b11111U, 0b00100U, 0b00100U, 0b00100U, 0b00110U},
    // 'u'
    GlyphRows{0b00000U, 0b00000U, 0b10001U, 0b10001U, 0b10001U, 0b10001U, 0b01111U},
    // 'v'
    GlyphRows{0b00000U, 0b00000U, 0b10001U, 0b10001U, 0b10001U, 0b01010U, 0b00100U},
    // 'w'
    GlyphRows{0b00000U, 0b00000U, 0b10001U, 0b10001U, 0b10101U, 0b10101U, 0b01010U},
    // 'x'
    GlyphRows{0b00000U, 0b00000U, 0b10001U, 0b01010U, 0b00100U, 0b01010U, 0b10001U},
    // 'y'
    GlyphRows{0b00000U, 0b00000U, 0b10001U, 0b10001U, 0b10001U, 0b01111U, 0b00001U},
    // 'z'
    GlyphRows{0b00000U, 0b00000U, 0b11111U, 0b00010U, 0b00100U, 0b01000U, 0b11111U},
    // '{'
    GlyphRows{0b00110U, 0b01000U, 0b01000U, 0b10000U, 0b01000U, 0b01000U, 0b00110U},
    // '|'
    GlyphRows{0b00100U, 0b00100U, 0b00100U, 0b00100U, 0b00100U, 0b00100U, 0b00100U},
    // '}'
    GlyphRows{0b01100U, 0b00010U, 0b00010U, 0b00001U, 0b00010U, 0b00010U, 0b01100U},
    // '~'
    GlyphRows{0b00000U, 0b00000U, 0b01001U, 0b10110U, 0b00000U, 0b00000U, 0b00000U},
};

/// @return true if @p row of @p glyph has its pixel at @p column on (column 0 is the leftmost).
[[nodiscard]] constexpr bool pixel_on(const GlyphRows& glyph, const std::uint32_t row,
                                      const std::uint32_t column) noexcept {
    const auto mask{static_cast<std::uint8_t>(1U << ((kFontWidth - 1U) - column))};
    return (glyph[static_cast<std::size_t>(row)] & mask) != 0;
}

/// Splits @p text into its lines of code points; a final '\n' adds no line.
[[nodiscard]] takt::Status split_lines(const std::string_view text,
                                         std::vector<std::u32string>& lines) noexcept {
    lines.clear();
    if (text.empty()) {
        return takt::Status::kInvalidArgument;
    }
    std::u32string line{};
    std::size_t offset{0U};
    while (offset < text.size()) {
        const takt::Result<char32_t> decoded{next_code_point(text, offset)};
        if (!decoded.has_value()) {
            return takt::Status::kInvalidArgument;
        }
        const char32_t code_point{decoded.value()};
        if (code_point == kNewline) {
            lines.push_back(line);
            line.clear();
        } else if (is_control(code_point)) {
            return takt::Status::kInvalidArgument;
        } else {
            line.push_back(code_point);
        }
    }
    if (text.back() != '\n') {
        lines.push_back(line);
    }
    return takt::Status::kOk;
}

/// Draws one line of @p text at @p top cell row, from cell column 0.
void draw_line(const std::u32string& line, const std::uint32_t top, const BannerOptions& options,
               Canvas& canvas) noexcept {
    for (std::size_t index{0U}; index < line.size(); ++index) {
        const std::uint32_t left{static_cast<std::uint32_t>(index) * (kFontWidth + options.spacing)};
        const GlyphRows glyph{font_glyph(line[index])};
        for (std::uint32_t row{0U}; row < kFontHeight; ++row) {
            for (std::uint32_t column{0U}; column < kFontWidth; ++column) {
                if (pixel_on(glyph, row, column)) {
                    canvas.at(left + column, top + row) = Cell{options.ink, kWhite};
                }
            }
        }
    }
}

/// Draws one line of @p text at @p top cell row, two pixel rows per cell.
void draw_compact_line(const std::u32string& line, const std::uint32_t top, const BannerOptions& options,
                       Canvas& canvas) noexcept {
    for (std::size_t index{0U}; index < line.size(); ++index) {
        const std::uint32_t left{static_cast<std::uint32_t>(index) * (kFontWidth + options.spacing)};
        const GlyphRows glyph{font_glyph(line[index])};
        for (std::uint32_t row{0U}; row < kCompactRows; ++row) {
            for (std::uint32_t column{0U}; column < kFontWidth; ++column) {
                const std::uint32_t upper_row{row * 2U};
                const std::uint32_t lower_row{upper_row + 1U};
                const bool upper{pixel_on(glyph, upper_row, column)};
                const bool lower{(lower_row < kFontHeight) && pixel_on(glyph, lower_row, column)};
                char32_t block{0U};
                if (upper && lower) {
                    block = U'\u2588';  // '█'
                } else if (upper) {
                    block = U'\u2580';  // '▀'
                } else if (lower) {
                    block = U'\u2584';  // '▄'
                } else {
                    continue;
                }
                canvas.at(left + column, top + row) = Cell{block, kWhite};
            }
        }
    }
}

}  // namespace

GlyphRows font_glyph(const char32_t code_point) noexcept {
    const std::uint32_t value{static_cast<std::uint32_t>(code_point)};
    if ((value < kFirstPrintable) || (value > kLastPrintable)) {
        return kFont[static_cast<std::uint32_t>(U'?') - kFirstPrintable];
    }
    return kFont[value - kFirstPrintable];
}

takt::Status render_banner(const std::string_view text, const BannerOptions& options, Canvas& canvas) noexcept {
    canvas.clear();
    if (!is_scalar_value(options.ink) || is_control(options.ink) || (options.spacing > kMaxSpacing)) {
        return takt::Status::kInvalidArgument;
    }
    std::vector<std::u32string> lines{};
    takt::Status status{split_lines(text, lines)};
    if (!takt::is_ok(status)) {
        return status;
    }
    std::uint64_t widest{0U};
    for (const std::u32string& line : lines) {
        const std::uint64_t letters{line.size()};
        const std::uint64_t width{letters == 0U ? 0U
                                                : (letters * kFontWidth) + ((letters - 1U) * options.spacing)};
        if (width > widest) {
            widest = width;
        }
    }
    const std::uint32_t rows_per_line{options.compact ? kCompactRows : kFontHeight};
    const std::uint64_t line_count{lines.size()};
    const std::uint64_t height{(line_count * rows_per_line) + ((line_count - 1U) * kLineGap)};
    if ((widest > static_cast<std::uint64_t>(kMaxCanvasSide)) ||
        (height > static_cast<std::uint64_t>(kMaxCanvasSide))) {
        return takt::Status::kResourceLimit;
    }
    status = canvas.reset(static_cast<std::uint32_t>(widest), static_cast<std::uint32_t>(height));
    if (!takt::is_ok(status)) {
        return status;
    }
    for (std::size_t index{0U}; index < lines.size(); ++index) {
        const std::uint32_t top{static_cast<std::uint32_t>(index) * (rows_per_line + kLineGap)};
        if (options.compact) {
            draw_compact_line(lines[index], top, options, canvas);
        } else {
            draw_line(lines[index], top, options, canvas);
        }
    }
    return takt::Status::kOk;
}

}  // namespace letter
