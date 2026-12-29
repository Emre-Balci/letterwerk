// Tests of letter/output/writers.hpp.
#include <cstdint>
#include <string>
#include <string_view>

#include "letter/output/writers.hpp"
#include "test_framework.hpp"

namespace {

constexpr letter::Rgb kBlack{0U, 0U, 0U};
constexpr letter::Rgb kWhite{255U, 255U, 255U};
constexpr letter::Rgb kRed{255U, 0U, 0U};
constexpr letter::Rgb kBlue{0U, 0U, 255U};
constexpr std::string_view kHtmlHeader{
    "<!DOCTYPE html>\n<html>\n<head>\n<meta charset=\"utf-8\">\n<title>ASCII art</title>\n"
    "<style>body{background:#000000;color:#cccccc}pre{font-family:monospace;line-height:1}</style>\n"
    "</head>\n<body>\n<pre>\n"};
constexpr std::string_view kHtmlFooter{"</pre>\n</body>\n</html>\n"};

letter::Canvas canvas_of(const std::uint32_t columns, const std::uint32_t rows) noexcept {
    letter::Canvas canvas{};
    static_cast<void>(canvas.reset(columns, rows));
    return canvas;
}

std::string text_of(const letter::Canvas& canvas, const letter::ColorMode color,
                    const bool trim = true) noexcept {
    std::string out{};
    const letter::TextOptions options{color, trim};
    letter::write_text(canvas, options, out);
    return out;
}

std::string html_of(const letter::Canvas& canvas, const bool color) noexcept {
    std::string out{};
    letter::write_html(canvas, color, out);
    return out;
}

}  // namespace

TEST_CASE(write_text_of_an_empty_canvas_appends_nothing) {
    const letter::Canvas canvas{};
    std::string out{"kept"};
    letter::TextOptions options{};
    letter::write_text(canvas, options, out);
    options.color = letter::ColorMode::kTrueColor;
    letter::write_text(canvas, options, out);
    CHECK(out == std::string_view{"kept"});
}

TEST_CASE(writers_ansi256_palette) {
    CHECK(letter::ansi256_color(0U) == kBlack);
    CHECK((letter::ansi256_color(1U) == letter::Rgb{205U, 0U, 0U}));
    CHECK((letter::ansi256_color(12U) == letter::Rgb{92U, 92U, 255U}));
    CHECK(letter::ansi256_color(15U) == kWhite);
    CHECK(letter::ansi256_color(16U) == kBlack);
    CHECK(letter::ansi256_color(21U) == kBlue);
    CHECK(letter::ansi256_color(196U) == kRed);
    CHECK(letter::ansi256_color(231U) == kWhite);
    CHECK((letter::ansi256_color(232U) == letter::Rgb{8U, 8U, 8U}));
    CHECK((letter::ansi256_color(255U) == letter::Rgb{238U, 238U, 238U}));
}

TEST_CASE(writers_ansi16_index) {
    CHECK(letter::ansi16_index(kBlack) == 0U);
    CHECK(letter::ansi16_index(kRed) == 9U);
    CHECK(letter::ansi16_index((letter::Rgb{200U, 0U, 0U})) == 1U);
    CHECK(letter::ansi16_index((letter::Rgb{250U, 250U, 250U})) == 15U);
    CHECK(letter::ansi16_index((letter::Rgb{128U, 128U, 128U})) == 8U);
    CHECK(letter::ansi16_index((letter::Rgb{0U, 0U, 238U})) == 4U);
}

TEST_CASE(writers_ansi256_index) {
    CHECK(letter::ansi256_index(kBlack) == 16U);
    CHECK(letter::ansi256_index(kWhite) == 231U);
    CHECK(letter::ansi256_index(kRed) == 196U);
    CHECK(letter::ansi256_index(kBlue) == 21U);
    CHECK(letter::ansi256_index((letter::Rgb{128U, 128U, 128U})) == 244U);
    CHECK(letter::ansi256_index((letter::Rgb{10U, 10U, 10U})) == 232U);
    CHECK(letter::ansi256_index((letter::Rgb{95U, 95U, 95U})) == 59U);
}

TEST_CASE(writers_text_plain_and_trim) {
    letter::Canvas canvas{canvas_of(3U, 2U)};
    canvas.at(0U, 0U).glyph = U'A';
    canvas.at(1U, 0U).glyph = U'B';
    canvas.at(1U, 1U).glyph = U'C';
    CHECK(text_of(canvas, letter::ColorMode::kNone, true) == std::string_view{"AB\n C\n"});
    CHECK(text_of(canvas, letter::ColorMode::kNone, false) == std::string_view{"AB \n C \n"});

    letter::Canvas special{canvas_of(3U, 1U)};
    special.at(0U, 0U).glyph = 0x0AU;    // a control character
    special.at(1U, 0U).glyph = 0xD800U;  // not a scalar value
    special.at(2U, 0U).glyph = 0x2588U;  // full block, three bytes
    CHECK(text_of(special, letter::ColorMode::kNone) == std::string_view{"??\xE2\x96\x88\n"});
}

TEST_CASE(writers_text_true_color) {
    letter::Canvas canvas{canvas_of(3U, 1U)};
    canvas.at(0U, 0U).glyph = U'A';
    canvas.at(0U, 0U).foreground = kRed;
    canvas.at(2U, 0U).glyph = U'B';
    canvas.at(2U, 0U).foreground = kRed;
    CHECK(text_of(canvas, letter::ColorMode::kTrueColor) ==
          std::string_view{"\x1b[0;38;2;255;0;0mA\x1b[0m \x1b[0;38;2;255;0;0mB\x1b[0m\n"});
}

TEST_CASE(writers_text_runs_share_one_escape) {
    letter::Canvas canvas{canvas_of(2U, 1U)};
    canvas.at(0U, 0U).glyph = U'A';
    canvas.at(0U, 0U).foreground = kRed;
    canvas.at(1U, 0U).glyph = U'A';
    canvas.at(1U, 0U).foreground = kRed;
    CHECK(text_of(canvas, letter::ColorMode::kAnsi16) == std::string_view{"\x1b[0;91mAA\x1b[0m\n"});
}

TEST_CASE(writers_text_background_256) {
    letter::Canvas canvas{canvas_of(1U, 1U)};
    canvas.at(0U, 0U).glyph = 0x2580U;
    canvas.at(0U, 0U).foreground = kRed;
    canvas.at(0U, 0U).background = kBlue;
    canvas.at(0U, 0U).has_background = true;
    CHECK(text_of(canvas, letter::ColorMode::kAnsi256) ==
          std::string_view{"\x1b[0;38;5;196;48;5;21m\xE2\x96\x80\x1b[0m\n"});
}

TEST_CASE(writers_text_ansi16_background) {
    letter::Canvas canvas{canvas_of(1U, 1U)};
    canvas.at(0U, 0U).glyph = U'X';
    canvas.at(0U, 0U).foreground = kRed;
    canvas.at(0U, 0U).background = letter::Rgb{0U, 0U, 238U};
    canvas.at(0U, 0U).has_background = true;
    CHECK(text_of(canvas, letter::ColorMode::kAnsi16) == std::string_view{"\x1b[0;91;44mX\x1b[0m\n"});
}

TEST_CASE(writers_text_trims_trailing_blanks_in_colour) {
    letter::Canvas canvas{canvas_of(3U, 1U)};
    canvas.at(0U, 0U).glyph = U'A';
    canvas.at(0U, 0U).foreground = kRed;
    CHECK(text_of(canvas, letter::ColorMode::kTrueColor, true) ==
          std::string_view{"\x1b[0;38;2;255;0;0mA\x1b[0m\n"});
    CHECK(text_of(canvas, letter::ColorMode::kTrueColor, false) ==
          std::string_view{"\x1b[0;38;2;255;0;0mA\x1b[0m  \n"});
}

TEST_CASE(writers_html_plain) {
    letter::Canvas canvas{canvas_of(2U, 1U)};
    canvas.at(0U, 0U).glyph = U'<';
    canvas.at(1U, 0U).glyph = U'&';
    std::string expected{kHtmlHeader};
    expected.append("&lt;&amp;\n");
    expected.append(kHtmlFooter);
    CHECK(html_of(canvas, false) == expected);
}

TEST_CASE(writers_html_colour_spans) {
    letter::Canvas canvas{canvas_of(3U, 1U)};
    canvas.at(0U, 0U).glyph = U'A';
    canvas.at(0U, 0U).foreground = kRed;
    canvas.at(2U, 0U).glyph = U'B';
    canvas.at(2U, 0U).foreground = kRed;
    canvas.at(2U, 0U).background = kBlue;
    canvas.at(2U, 0U).has_background = true;
    std::string expected{kHtmlHeader};
    expected.append("<span style=\"color:#ff0000\">A</span> <span "
                    "style=\"color:#ff0000;background-color:#0000ff\">B</span>\n");
    expected.append(kHtmlFooter);
    CHECK(html_of(canvas, true) == expected);
}

TEST_CASE(writers_html_empty_canvas) {
    const letter::Canvas canvas{};
    std::string expected{kHtmlHeader};
    expected.append(kHtmlFooter);
    CHECK(html_of(canvas, false) == expected);
}

TEST_CASE(writers_ansi256_grey_tie_rounds_up) {
    CHECK(letter::ansi256_index((letter::Rgb{13U, 13U, 13U})) == 233U);
}

TEST_CASE(writers_styles_compare_codes) {
    letter::Canvas canvas{canvas_of(2U, 1U)};
    canvas.at(0U, 0U).glyph = U'A';
    canvas.at(0U, 0U).foreground = letter::Rgb{200U, 0U, 0U};
    canvas.at(1U, 0U).glyph = U'B';
    canvas.at(1U, 0U).foreground = letter::Rgb{210U, 0U, 0U};
    CHECK(text_of(canvas, letter::ColorMode::kAnsi16) == std::string_view{"\x1b[0;31mAB\x1b[0m\n"});
}

TEST_CASE(writers_unknown_color_mode_is_plain) {
    letter::Canvas canvas{canvas_of(3U, 1U)};
    canvas.at(0U, 0U).glyph = U'A';
    canvas.at(1U, 0U).glyph = U'B';
    letter::TextOptions options{};
    options.color = static_cast<letter::ColorMode>(9U);
    std::string out{};
    letter::write_text(canvas, options, out);
    CHECK(out == text_of(canvas, letter::ColorMode::kNone));
    CHECK(out == std::string_view{"AB\n"});
}

TEST_CASE(writers_html_runs_ignore_unused_background) {
    letter::Canvas canvas{canvas_of(2U, 1U)};
    canvas.at(0U, 0U).glyph = U'A';
    canvas.at(0U, 0U).foreground = kRed;
    canvas.at(0U, 0U).background = kBlue;
    canvas.at(1U, 0U).glyph = U'B';
    canvas.at(1U, 0U).foreground = kRed;
    canvas.at(1U, 0U).background = letter::Rgb{0U, 255U, 0U};
    std::string expected{kHtmlHeader};
    expected.append("<span style=\"color:#ff0000\">AB</span>\n");
    expected.append(kHtmlFooter);
    CHECK(html_of(canvas, true) == expected);
}
