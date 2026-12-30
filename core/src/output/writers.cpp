#include "letter/output/writers.hpp"

#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "letter/text/utf8.hpp"
#include "takt/numeric/float.hpp"

namespace letter {
namespace {

constexpr std::array<Rgb, 16U> kStandardColors{
    Rgb{0U, 0U, 0U},       Rgb{205U, 0U, 0U},     Rgb{0U, 205U, 0U},     Rgb{205U, 205U, 0U},
    Rgb{0U, 0U, 238U},     Rgb{205U, 0U, 205U},   Rgb{0U, 205U, 205U},   Rgb{229U, 229U, 229U},
    Rgb{127U, 127U, 127U}, Rgb{255U, 0U, 0U},     Rgb{0U, 255U, 0U},     Rgb{255U, 255U, 0U},
    Rgb{92U, 92U, 255U},   Rgb{255U, 0U, 255U},   Rgb{0U, 255U, 255U},   Rgb{255U, 255U, 255U},
};

constexpr std::array<std::uint8_t, 6U> kCubeLevels{0U, 95U, 135U, 175U, 215U, 255U};
constexpr std::array<char, 16U> kHexDigits{'0', '1', '2', '3', '4', '5', '6', '7',
                                          '8', '9', 'a', 'b', 'c', 'd', 'e', 'f'};
constexpr std::string_view kHtmlHeader{
    "<!DOCTYPE html>\n<html>\n<head>\n<meta charset=\"utf-8\">\n<title>ASCII art</title>\n"
    "<style>body{background:#000000;color:#cccccc}pre{font-family:monospace;line-height:1}</style>\n"
    "</head>\n<body>\n<pre>\n"};
constexpr std::string_view kHtmlFooter{"</pre>\n</body>\n</html>\n"};

/// A cell's style as the codes of the current colour mode: for kAnsi16 and kAnsi256 the palette index
/// is kept in the first channel of the colour, for kTrueColor the colour itself.
struct Style final {
    bool active{false};
    Rgb foreground{};
    Rgb background{};
    bool has_background{false};
};

[[nodiscard]] std::int32_t squared_distance(const Rgb lhs, const Rgb rhs) noexcept {
    const std::int32_t red{static_cast<std::int32_t>(lhs.r) - static_cast<std::int32_t>(rhs.r)};
    const std::int32_t green{static_cast<std::int32_t>(lhs.g) - static_cast<std::int32_t>(rhs.g)};
    const std::int32_t blue{static_cast<std::int32_t>(lhs.b) - static_cast<std::int32_t>(rhs.b)};
    return (red * red) + (green * green) + (blue * blue);
}

[[nodiscard]] std::uint8_t cube_level(const std::uint8_t value) noexcept {
    std::uint8_t level{0U};
    if (value < 48U) {
        level = 0U;
    } else if (value < 115U) {
        level = 1U;
    } else {
        level = static_cast<std::uint8_t>((value - 35U) / 40U);
    }
    return level;
}

void append_number(std::string& out, const std::uint32_t value) noexcept {
    std::array<char, 10U> buffer{};
    const auto result{std::to_chars(buffer.data(), buffer.data() + buffer.size(), value)};
    out.append(buffer.data(), static_cast<std::size_t>(result.ptr - buffer.data()));
}

void append_hex_byte(std::string& out, const std::uint8_t value) noexcept {
    out.push_back(kHexDigits[static_cast<std::size_t>(value >> 4U)]);
    out.push_back(kHexDigits[value & 0x0FU]);
}

void append_text_glyph(const char32_t glyph, std::string& out) noexcept {
    if (!is_scalar_value(glyph) || is_control(glyph)) {
        out.push_back('?');
    } else {
        static_cast<void>(append_utf8(glyph, out));  // it cannot fail: a scalar value, checked above
    }
}

void append_html_glyph(const char32_t glyph, std::string& out) noexcept {
    if (!is_scalar_value(glyph) || is_control(glyph)) {
        out.push_back('?');
    } else if (glyph == U'&') {
        out.append("&amp;");
    } else if (glyph == U'<') {
        out.append("&lt;");
    } else if (glyph == U'>') {
        out.append("&gt;");
    } else if (glyph == U'"') {
        out.append("&quot;");
    } else {
        static_cast<void>(append_utf8(glyph, out));  // it cannot fail: a scalar value, checked above
    }
}

[[nodiscard]] Style cell_style(const Cell& cell, const ColorMode mode) noexcept {
    Style style{};
    if (!is_blank(cell)) {
        switch (mode) {
            case ColorMode::kAnsi16:
                style.active = true;
                style.foreground = Rgb{ansi16_index(cell.foreground), 0U, 0U};
                style.has_background = cell.has_background;
                if (cell.has_background) {
                    style.background = Rgb{ansi16_index(cell.background), 0U, 0U};
                }
                break;
            case ColorMode::kAnsi256:
                style.active = true;
                style.foreground = Rgb{ansi256_index(cell.foreground), 0U, 0U};
                style.has_background = cell.has_background;
                if (cell.has_background) {
                    style.background = Rgb{ansi256_index(cell.background), 0U, 0U};
                }
                break;
            case ColorMode::kTrueColor:
                style.active = true;
                style.foreground = cell.foreground;
                style.has_background = cell.has_background;
                if (cell.has_background) {
                    style.background = cell.background;
                }
                break;
            case ColorMode::kNone:
            default:
                break;
        }
    }
    return style;
}

[[nodiscard]] bool same_style(const Style& lhs, const Style& rhs) noexcept {
    bool same{lhs.active == rhs.active};
    if (same && lhs.active) {
        same = (lhs.foreground == rhs.foreground) && (lhs.has_background == rhs.has_background) &&
               (!lhs.has_background || (lhs.background == rhs.background));
    }
    return same;
}

void append_style(std::string& out, const Style& style, const ColorMode mode) noexcept {
    if (!style.active) {
        out.append("\x1b[0m");
        return;
    }
    out.append("\x1b[0;");
    switch (mode) {
        case ColorMode::kAnsi16: {
            const std::uint8_t index{style.foreground.r};
            const std::uint32_t code{(index < 8U) ? (30U + index) : (90U + (index - 8U))};
            append_number(out, code);
            if (style.has_background) {
                const std::uint8_t background_index{style.background.r};
                const std::uint32_t background_code{(background_index < 8U)
                                                        ? (40U + background_index)
                                                        : (100U + (background_index - 8U))};
                out.push_back(';');
                append_number(out, background_code);
            }
            break;
        }
        case ColorMode::kAnsi256:
            out.append("38;5;");
            append_number(out, static_cast<std::uint32_t>(style.foreground.r));
            if (style.has_background) {
                out.append(";48;5;");
                append_number(out, static_cast<std::uint32_t>(style.background.r));
            }
            break;
        case ColorMode::kTrueColor:
            out.append("38;2;");
            append_number(out, static_cast<std::uint32_t>(style.foreground.r));
            out.push_back(';');
            append_number(out, static_cast<std::uint32_t>(style.foreground.g));
            out.push_back(';');
            append_number(out, static_cast<std::uint32_t>(style.foreground.b));
            if (style.has_background) {
                out.append(";48;2;");
                append_number(out, static_cast<std::uint32_t>(style.background.r));
                out.push_back(';');
                append_number(out, static_cast<std::uint32_t>(style.background.g));
                out.push_back(';');
                append_number(out, static_cast<std::uint32_t>(style.background.b));
            }
            break;
        case ColorMode::kNone:
        default:
            break;
    }
    out.push_back('m');
}

[[nodiscard]] bool same_html_style(const Cell& lhs, const Cell& rhs) noexcept {
    bool same{(lhs.foreground == rhs.foreground) && (lhs.has_background == rhs.has_background)};
    if (same && lhs.has_background) {
        same = lhs.background == rhs.background;
    }
    return same;
}

/// @return the end of the run of cells that starts at @p column and shares its HTML style: at most @p end.
[[nodiscard]] std::uint32_t html_run_end(const Canvas& canvas, const std::uint32_t row, const std::uint32_t column,
                                         const std::uint32_t end) noexcept {
    const Cell& first{canvas.at(column, row)};
    std::uint32_t run_end{column + 1U};
    while (run_end < end) {
        const Cell& next{canvas.at(run_end, row)};
        if (is_blank(next) || !same_html_style(first, next)) {
            break;
        }
        ++run_end;
    }
    return run_end;
}

void append_hex_color(std::string& out, const Rgb color) noexcept {
    append_hex_byte(out, color.r);
    append_hex_byte(out, color.g);
    append_hex_byte(out, color.b);
}

/// Appends the cells from @p column up to @p run_end as one span with the style of the first.
void append_html_span(const Canvas& canvas, const std::uint32_t row, const std::uint32_t column,
                      const std::uint32_t run_end, std::string& out) noexcept {
    const Cell& cell{canvas.at(column, row)};
    out.append("<span style=\"color:#");
    append_hex_color(out, cell.foreground);
    if (cell.has_background) {
        out.append(";background-color:#");
        append_hex_color(out, cell.background);
    }
    out.append("\">");
    for (std::uint32_t index{column}; index < run_end; ++index) {
        append_html_glyph(canvas.at(index, row).glyph, out);
    }
    out.append("</span>");
}

}  // namespace

Rgb ansi256_color(const std::uint8_t index) noexcept {
    Rgb color{};
    if (index < 16U) {
        color = kStandardColors[static_cast<std::size_t>(index)];
    } else if (index < 232U) {
        const std::uint8_t offset{static_cast<std::uint8_t>(index - 16U)};
        const std::uint8_t red{static_cast<std::uint8_t>(offset / 36U)};
        const std::uint8_t green{static_cast<std::uint8_t>((offset % 36U) / 6U)};
        const std::uint8_t blue{static_cast<std::uint8_t>(offset % 6U)};
        color = Rgb{kCubeLevels[static_cast<std::size_t>(red)], kCubeLevels[static_cast<std::size_t>(green)],
                    kCubeLevels[static_cast<std::size_t>(blue)]};
    } else {
        const std::uint8_t level{static_cast<std::uint8_t>(8U + (10U * (index - 232U)))};
        color = Rgb{level, level, level};
    }
    return color;
}

std::uint8_t ansi16_index(const Rgb color) noexcept {
    std::size_t best_index{0U};
    std::int32_t best_distance{squared_distance(color, kStandardColors[0U])};
    for (std::size_t index{1U}; index < kStandardColors.size(); ++index) {
        const std::int32_t distance{squared_distance(color, kStandardColors[index])};
        if (distance < best_distance) {
            best_distance = distance;
            best_index = index;
        }
    }
    return static_cast<std::uint8_t>(best_index);
}

std::uint8_t ansi256_index(const Rgb color) noexcept {
    const std::uint8_t red{cube_level(color.r)};
    const std::uint8_t green{cube_level(color.g)};
    const std::uint8_t blue{cube_level(color.b)};
    const std::uint8_t cube_index{
        static_cast<std::uint8_t>(16U + (36U * red) + (6U * green) + blue)};

    const double mean{(static_cast<double>(color.r) + static_cast<double>(color.g) +
                       static_cast<double>(color.b)) /
                      3.0};
    const std::int32_t grey_step{
        takt::saturating_cast<std::int32_t>(std::round((mean - 8.0) / 10.0))};
    std::int32_t clamped_step{grey_step};
    if (clamped_step < 0) {
        clamped_step = 0;
    } else if (clamped_step > 23) {
        clamped_step = 23;
    }
    const std::uint8_t grey_index{static_cast<std::uint8_t>(232 + clamped_step)};

    return (squared_distance(color, ansi256_color(cube_index)) <=
            squared_distance(color, ansi256_color(grey_index)))
               ? cube_index
               : grey_index;
}

void write_text(const Canvas& canvas, const TextOptions& options, std::string& out) noexcept {
    ColorMode mode{options.color};
    switch (mode) {
        case ColorMode::kNone:
        case ColorMode::kAnsi16:
        case ColorMode::kAnsi256:
        case ColorMode::kTrueColor:
            break;
        default:
            mode = ColorMode::kNone;
            break;
    }
    const bool color{mode != ColorMode::kNone};
    for (std::uint32_t row{0U}; row < canvas.rows(); ++row) {
        std::uint32_t end{canvas.columns()};
        if (options.trim) {
            while ((end > 0U) && is_blank(canvas.at(end - 1U, row))) {
                --end;
            }
        }
        Style current{};
        for (std::uint32_t column{0U}; column < end; ++column) {
            const Cell& cell{canvas.at(column, row)};
            if (color) {
                const Style style{cell_style(cell, mode)};
                if (!same_style(style, current)) {
                    append_style(out, style, mode);
                    current = style;
                }
            }
            append_text_glyph(cell.glyph, out);
        }
        if (color && current.active) {
            out.append("\x1b[0m");
        }
        out.push_back('\n');
    }
}

void write_html(const Canvas& canvas, const bool color, std::string& out) noexcept {
    out.append(kHtmlHeader);
    for (std::uint32_t row{0U}; row < canvas.rows(); ++row) {
        std::uint32_t end{canvas.columns()};
        while ((end > 0U) && is_blank(canvas.at(end - 1U, row))) {
            --end;
        }
        std::uint32_t column{0U};
        while (column < end) {
            const Cell& cell{canvas.at(column, row)};
            if (!color || is_blank(cell)) {
                append_html_glyph(cell.glyph, out);
                ++column;
            } else {
                const std::uint32_t run_end{html_run_end(canvas, row, column, end)};
                append_html_span(canvas, row, column, run_end, out);
                column = run_end;
            }
        }
        out.push_back('\n');
    }
    out.append(kHtmlFooter);
}

}  // namespace letter
