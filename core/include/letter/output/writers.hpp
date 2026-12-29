/// @file writers.hpp
/// @brief The art as text: plain UTF-8, UTF-8 with ANSI colour escapes, or an HTML page; and xterm's palettes.

#ifndef LETTER_OUTPUT_WRITERS_HPP
#define LETTER_OUTPUT_WRITERS_HPP

#include <cstdint>
#include <string>

#include "letter/image/color.hpp"
#include "letter/render/canvas.hpp"

namespace letter {

/// How colours are written to a terminal.
enum class ColorMode : std::uint8_t {
    kNone,       ///< glyphs only
    kAnsi16,     ///< the 16 standard colours: SGR 30–37 and 90–97 (foreground), 40–47 and 100–107 (background)
    kAnsi256,    ///< xterm's 256 colours: SGR 38;5;N and 48;5;N
    kTrueColor,  ///< 24-bit colour: SGR 38;2;R;G;B and 48;2;R;G;B
};

/// @return colour @p index of xterm's 256-colour palette. 0–15 are the standard colours: (0,0,0) (205,0,0)
///         (0,205,0) (205,205,0) (0,0,238) (205,0,205) (0,205,205) (229,229,229) (127,127,127) (255,0,0)
///         (0,255,0) (255,255,0) (92,92,255) (255,0,255) (0,255,255) (255,255,255). 16–231 are the 6 × 6 × 6
///         cube: index 16 + 36 r + 6 g + b, each of r, g, b from 0 to 5 standing for the level 0, 95, 135, 175,
///         215 or 255. 232–255 are the greys 8 + 10 × (index − 232).
[[nodiscard]] Rgb ansi256_color(std::uint8_t index) noexcept;

/// @return the index (0–15) of the standard colour nearest to @p color: the smallest squared distance
///         (Δr² + Δg² + Δb²), and the lowest index on a tie.
[[nodiscard]] std::uint8_t ansi16_index(Rgb color) noexcept;

/// @return the index (16–255) nearest to @p color among the cube and the greys; 0–15 are never chosen, because
///         terminals let users change them. The cube candidate takes per channel the nearest level, the higher
///         one on a tie (the rule of tmux's colour_to_6cube(): 0 if v < 48, 1 if v < 115, else (v − 35) / 40 in
///         integer division). The grey candidate is 232 + i with i = std::round((m − 8) / 10) (half away from
///         zero, not takt::saturating_round) clamped to [0, 23], m = (r + g + b) / 3 in double; e.g. (13, 13, 13)
///         has (13 − 8) / 10 = 0.5, so i = 1 and the grey candidate is 233. Of the two candidates, the one at the
///         smaller squared distance wins, the cube on a tie.
[[nodiscard]] std::uint8_t ansi256_index(Rgb color) noexcept;

/// How write_text() writes.
struct TextOptions final {
    ColorMode color{ColorMode::kNone};
    bool trim{true};  ///< leave out the blank cells (is_blank()) at the end of each line
};

/// Appends the art to @p out as UTF-8 text: each row, then '\n'. Nothing for an empty canvas.
/// - A glyph that is not a scalar value, or is a control character, is written as '?'.
/// - With @p options.trim, each line ends after its last cell that is not blank.
/// - kNone writes the glyphs only.
/// - The colour modes give every cell a style: none for a blank cell, otherwise its foreground code and, when
///   has_background, its background code. Codes: kAnsi16 "30+i" or "90+(i−8)" for the foreground and "40+i" or
///   "100+(i−8)" for the background, i = ansi16_index(); kAnsi256 "38;5;N" and "48;5;N", N = ansi256_index();
///   kTrueColor "38;2;R;G;B" and "48;2;R;G;B" with the exact colour. Numbers are decimal without leading zeros.
///   Each line starts with the style none in effect. Before each cell whose style differs from the one in
///   effect, write the new one — ESC "[0m" for none, ESC "[0;" fg "m" or ESC "[0;" fg ";" bg "m" otherwise — and
///   it is then in effect. Styles are compared by their codes: two cells whose colours give the same codes (e.g.
///   (200,0,0) and (210,0,0) are both index 1 in kAnsi16) share a style and get no new escape. At the end of the
///   line, if the style in effect is not none, write ESC "[0m"; then '\n'. Example, kTrueColor, a red 'A', a
///   blank cell and a red 'B': "\x1b[0;38;2;255;0;0mA\x1b[0m \x1b[0;38;2;255;0;0mB\x1b[0m\n".
/// - A ColorMode outside the enumeration is written as kNone.
void write_text(const Canvas& canvas, const TextOptions& options, std::string& out) noexcept;

/// Appends the art to @p out as an HTML page, exactly:
///     "<!DOCTYPE html>\n<html>\n<head>\n<meta charset=\"utf-8\">\n<title>ASCII art</title>\n"
///     "<style>body{background:#000000;color:#cccccc}pre{font-family:monospace;line-height:1}</style>\n"
///     "</head>\n<body>\n<pre>\n"
/// then each row followed by '\n', then "</pre>\n</body>\n</html>\n". An empty canvas gives no rows.
/// In a row, the blank cells at its end are left out; '&', '<', '>' and '"' are written as "&amp;", "&lt;",
/// "&gt;" and "&quot;", and a glyph that is not a scalar value or is a control character as '?'. With @p color,
/// each run — a longest sequence of consecutive non-blank cells with the same foreground, the same
/// has_background and, when has_background, the same background — is wrapped in
/// "<span style=\"color:#rrggbb\">" … "</span>", or "<span style=\"color:#rrggbb;background-color:#rrggbb\">"
/// for cells with a background (hexadecimal in lower case); blank cells stay outside the spans.
void write_html(const Canvas& canvas, bool color, std::string& out) noexcept;

}  // namespace letter

#endif  // LETTER_OUTPUT_WRITERS_HPP
