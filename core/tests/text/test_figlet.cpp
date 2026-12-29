// Tests of letter/text/figlet.hpp: the FIGlet font loader and full-width banners.
#include "letter/text/figlet.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "letter/render/canvas.hpp"
#include "letter/text/utf8.hpp"
#include "takt/core/status.hpp"
#include "takt/file/whole_file.hpp"
#include "temp_directory.hpp"
#include "test_framework.hpp"

namespace {

constexpr std::uint32_t kTestHeight{2U};
constexpr std::uint32_t kRequiredGlyphCount{95U};
constexpr char32_t kHardblank{U'$'};
constexpr std::array<char32_t, 7U> kGermanCodePoints{
    char32_t{0xC4U}, char32_t{0xD6U}, char32_t{0xDCU}, char32_t{0xE4U},
    char32_t{0xF6U}, char32_t{0xFCU}, char32_t{0xDFU}};

void append_code_point(const char32_t code_point, std::string& text) noexcept {
    static_cast<void>(letter::append_utf8(code_point, text));
}

std::string font_header(const std::uint32_t height, const char32_t hardblank) noexcept {
    std::string text{"flf2a"};
    append_code_point(hardblank, text);
    text += ' ';
    text += std::to_string(height);
    text += " 1 4 -1 1\n";
    return text;
}

std::string glyph_fill(const char32_t code_point, const char32_t hardblank) noexcept {
    const char32_t shown{(code_point == U' ') ? hardblank : code_point};
    std::string fill{};
    append_code_point(shown, fill);
    append_code_point(shown, fill);
    return fill;
}

void append_glyph(std::string& text, const char32_t code_point, const std::uint32_t height,
                  const char32_t hardblank) noexcept {
    const std::string fill{glyph_fill(code_point, hardblank)};
    for (std::uint32_t row{0U}; row < height; ++row) {
        text += fill;
        text += ((row + 1U) == height) ? "@@" : "@";
        text += '\n';
    }
}

void append_required_glyphs(std::string& text, const std::uint32_t height,
                            const char32_t hardblank) noexcept {
    for (std::uint32_t index{0U}; index < kRequiredGlyphCount; ++index) {
        const char32_t code_point{static_cast<char32_t>(0x20U + index)};
        append_glyph(text, code_point, height, hardblank);
    }
}

std::string required_font(const std::uint32_t height, const char32_t hardblank) noexcept {
    std::string text{font_header(height, hardblank)};
    text += "comment\n";
    append_required_glyphs(text, height, hardblank);
    return text;
}

void append_german_glyphs(std::string& text, const std::uint32_t height,
                          const char32_t hardblank) noexcept {
    for (const char32_t code_point : kGermanCodePoints) {
        append_glyph(text, code_point, height, hardblank);
    }
}

std::vector<std::uint8_t> bytes_of(const std::string_view text) noexcept {
    std::vector<std::uint8_t> data{};
    data.reserve(text.size());
    for (const char character : text) {
        data.push_back(static_cast<std::uint8_t>(character));
    }
    return data;
}

std::string row_text(const letter::Canvas& canvas, const std::uint32_t row) noexcept {
    std::string text{};
    letter::append_row_glyphs(canvas, row, text);
    return text;
}

void check_single_row(const letter::FigletFont& font, const char32_t code_point,
                      const std::u32string& expected) noexcept {
    const letter::FigletGlyph* glyph{font.find(code_point)};
    REQUIRE(glyph != nullptr);
    REQUIRE(glyph->rows.size() == 1U);
    CHECK(glyph->rows[0U] == expected);
}

void check_bad_font(const std::string_view text) noexcept {
    letter::FigletFont font{};
    CHECK(font.load(text) == takt::Status::kInvalidArgument);
    CHECK(font.empty());
    CHECK(font.height() == 0U);
}

void check_render_failure(const letter::FigletFont& font, const std::string_view text,
                          const takt::Status expected) noexcept {
    letter::Canvas canvas{};
    CHECK(canvas.reset(1U, 1U) == takt::Status::kOk);
    CHECK(letter::render_figlet(font, text, canvas) == expected);
    CHECK(canvas.empty());
}

/// A height-1 font whose first glyphs use every end-mark form and CRLF line ends; 'F' is "A@@@".
std::string end_mark_font() noexcept {
    std::string text{font_header(1U, kHardblank)};
    text += "comment\n";
    for (std::uint32_t index{0U}; index < kRequiredGlyphCount; ++index) {
        const char32_t code_point{static_cast<char32_t>(0x20U + index)};
        if (code_point == U'A') {
            text += "AA@\n";
        } else if (code_point == U'B') {
            text += "BB@@\n";
        } else if (code_point == U'C') {
            text += "CC#\n";
        } else if (code_point == U'D') {
            text += "DD##\n";
        } else if (code_point == U'E') {
            text += "EE@\r\n";
        } else if (code_point == U'F') {
            text += "A@@@\n";
        } else {
            append_glyph(text, code_point, 1U, kHardblank);
        }
    }
    return text;
}

/// A height-2 font whose 'A' rows have different lengths before the end mark.
std::string padded_font() noexcept {
    std::string text{font_header(kTestHeight, kHardblank)};
    text += "comment\n";
    for (std::uint32_t index{0U}; index < kRequiredGlyphCount; ++index) {
        const char32_t code_point{static_cast<char32_t>(0x20U + index)};
        if (code_point == U'A') {
            text += "A@\nAAA@@\n";
        } else {
            append_glyph(text, code_point, kTestHeight, kHardblank);
        }
    }
    return text;
}

}  // namespace

TEST_CASE(figlet_rejects_empty_input) {
    letter::FigletFont font{};
    CHECK(font.load("") == takt::Status::kInvalidArgument);
    CHECK(font.empty());
    CHECK(font.load_file(nullptr) == takt::Status::kInvalidArgument);
    letter::Canvas canvas{};
    REQUIRE(canvas.reset(1U, 1U) == takt::Status::kOk);
    CHECK(letter::render_figlet(font, "a", canvas) == takt::Status::kInvalidArgument);
    CHECK(canvas.empty());
}

TEST_CASE(figlet_loads_the_required_glyphs) {
    letter::FigletFont font{};
    REQUIRE(font.load(required_font(kTestHeight, kHardblank)) == takt::Status::kOk);
    CHECK(!font.empty());
    CHECK(font.height() == kTestHeight);

    const letter::FigletGlyph* a{font.find(U'A')};
    REQUIRE(a != nullptr);
    REQUIRE(a->rows.size() == 2U);
    CHECK(a->rows[0U] == std::u32string{U"AA"});
    CHECK(a->rows[1U] == std::u32string{U"AA"});

    const letter::FigletGlyph* space{font.find(U' ')};
    REQUIRE(space != nullptr);
    REQUIRE(space->rows.size() == 2U);
    CHECK(space->rows[0U] == std::u32string{U"  "});
    CHECK(space->rows[1U] == std::u32string{U"  "});

    CHECK(font.find(0xC4U) == nullptr);
}

TEST_CASE(figlet_end_marks_and_cr) {
    letter::FigletFont font{};
    REQUIRE(font.load(end_mark_font()) == takt::Status::kOk);
    CHECK(font.height() == 1U);
    check_single_row(font, U'A', std::u32string{U"AA"});
    check_single_row(font, U'B', std::u32string{U"BB"});
    check_single_row(font, U'C', std::u32string{U"CC"});
    check_single_row(font, U'D', std::u32string{U"DD"});
    check_single_row(font, U'E', std::u32string{U"EE"});
    check_single_row(font, U'F', std::u32string{U"A"});
}

TEST_CASE(figlet_pads_rows) {
    letter::FigletFont font{};
    REQUIRE(font.load(padded_font()) == takt::Status::kOk);
    const letter::FigletGlyph* a{font.find(U'A')};
    REQUIRE(a != nullptr);
    REQUIRE(a->rows.size() == 2U);
    CHECK(a->rows[0U] == std::u32string{U"A  "});
    CHECK(a->rows[1U] == std::u32string{U"AAA"});
}

TEST_CASE(figlet_german_and_code_tags) {
    std::string text{required_font(kTestHeight, kHardblank)};
    append_german_glyphs(text, kTestHeight, kHardblank);
    text += "0x263A smiley\n";
    append_glyph(text, 0x263AU, kTestHeight, kHardblank);
    text += "945 alpha\n";
    append_glyph(text, 945U, kTestHeight, kHardblank);
    text += "-5 skipped\n";
    append_glyph(text, U'X', kTestHeight, kHardblank);
    text += "0x110000 skipped\n";
    append_glyph(text, U'Y', kTestHeight, kHardblank);
    text += "945 again\n";
    append_glyph(text, U'Z', kTestHeight, kHardblank);

    letter::FigletFont font{};
    REQUIRE(font.load(text) == takt::Status::kOk);
    CHECK(font.find(0xC4U) != nullptr);
    CHECK(font.find(0xDFU) != nullptr);
    CHECK(font.find(0x263AU) != nullptr);
    const letter::FigletGlyph* alpha{font.find(945U)};
    REQUIRE(alpha != nullptr);
    REQUIRE(alpha->rows.size() == kTestHeight);
    const std::u32string expected_alpha(2U, static_cast<char32_t>(945U));
    CHECK(alpha->rows[0U] == expected_alpha);
    CHECK(alpha->rows[1U] == expected_alpha);
    CHECK(font.find(0x110000U) == nullptr);
}

TEST_CASE(figlet_rejects_bad_fonts) {
    // Each header is wrong in one way only: the comment line and the 95 required glyphs (of the height that the
    // header states, where that is possible) follow, so the font fails because of its header alone.
    const auto with_glyphs = [](const std::string_view header, const std::uint32_t height) noexcept {
        std::string text{header};
        text += "comment\n";
        append_required_glyphs(text, height, kHardblank);
        return text;
    };
    check_bad_font(with_glyphs("flf2b$ 2 1 4 -1 1\n", kTestHeight));
    check_bad_font(with_glyphs("flf2a$ 0 1 4 -1 1\n", 1U));
    check_bad_font(with_glyphs("flf2a$ 65 1 4 -1 1\n", 65U));
    check_bad_font(with_glyphs("flf2a$ 2 0 4 -1 1\n", kTestHeight));
    check_bad_font(with_glyphs("flf2a$ 2 3 4 -1 1\n", kTestHeight));
    std::string no_comment_count{"flf2a$ 2 1 4 -1\n"};  // comment_lines missing; no comment line follows
    append_required_glyphs(no_comment_count, kTestHeight, kHardblank);
    check_bad_font(no_comment_count);
    // The same fonts with a correct header load, so the checks above fail for their header only.
    letter::FigletFont good{};
    CHECK(good.load(with_glyphs("flf2a$ 2 1 4 -1 1\n", kTestHeight)) == takt::Status::kOk);
    CHECK(good.load(with_glyphs("flf2a$ 64 1 4 -1 1\n", 64U)) == takt::Status::kOk);

    std::string short_font{font_header(kTestHeight, kHardblank)};
    short_font += "comment\n";
    for (std::uint32_t index{0U}; index < 50U; ++index) {
        append_glyph(short_font, static_cast<char32_t>(0x20U + index), kTestHeight, kHardblank);
    }
    check_bad_font(short_font);

    std::string bad_tag{required_font(kTestHeight, kHardblank)};
    append_german_glyphs(bad_tag, kTestHeight, kHardblank);
    bad_tag += "12x\n";
    append_glyph(bad_tag, U'A', kTestHeight, kHardblank);
    check_bad_font(bad_tag);

    std::string long_line{font_header(1U, kHardblank)};
    long_line += "comment\n";
    long_line.append(257U, 'A');
    long_line += "@\n";
    for (std::uint32_t index{1U}; index < kRequiredGlyphCount; ++index) {
        append_glyph(long_line, static_cast<char32_t>(0x20U + index), 1U, kHardblank);
    }
    check_bad_font(long_line);

    std::string malformed{font_header(1U, kHardblank)};
    malformed += "comment\n";
    malformed += "\xFF@\n";
    for (std::uint32_t index{1U}; index < kRequiredGlyphCount; ++index) {
        append_glyph(malformed, static_cast<char32_t>(0x20U + index), 1U, kHardblank);
    }
    check_bad_font(malformed);
}

TEST_CASE(figlet_render_full_width) {
    letter::FigletFont font{};
    REQUIRE(font.load(required_font(kTestHeight, kHardblank)) == takt::Status::kOk);
    letter::Canvas canvas{};

    REQUIRE(letter::render_figlet(font, "AB", canvas) == takt::Status::kOk);
    CHECK(canvas.columns() == 4U);
    CHECK(canvas.rows() == 2U);
    CHECK(row_text(canvas, 0U) == std::string_view{"AABB"});
    CHECK(row_text(canvas, 1U) == std::string_view{"AABB"});
    CHECK((canvas.at(0U, 0U) == letter::Cell{U'A', letter::Rgb{255U, 255U, 255U}, letter::Rgb{}, false}));
    CHECK((canvas.at(2U, 1U) == letter::Cell{U'B', letter::Rgb{255U, 255U, 255U}, letter::Rgb{}, false}));

    REQUIRE(letter::render_figlet(font, "A B", canvas) == takt::Status::kOk);
    CHECK(canvas.columns() == 6U);
    CHECK(canvas.rows() == 2U);
    CHECK(row_text(canvas, 0U) == std::string_view{"AA  BB"});
    CHECK(row_text(canvas, 1U) == std::string_view{"AA  BB"});
    CHECK(canvas.at(2U, 0U) == letter::Cell{});
    CHECK(canvas.at(3U, 1U) == letter::Cell{});

    REQUIRE(letter::render_figlet(font, "A\nB", canvas) == takt::Status::kOk);
    CHECK(canvas.columns() == 2U);
    CHECK(canvas.rows() == 4U);
    CHECK(row_text(canvas, 0U) == std::string_view{"AA"});
    CHECK(row_text(canvas, 1U) == std::string_view{"AA"});
    CHECK(row_text(canvas, 2U) == std::string_view{"BB"});
    CHECK(row_text(canvas, 3U) == std::string_view{"BB"});
}

TEST_CASE(figlet_render_missing_code_points) {
    letter::FigletFont font{};
    REQUIRE(font.load(required_font(kTestHeight, kHardblank)) == takt::Status::kOk);
    // The 95 required glyphs always include '?' (U+003F), so a valid font cannot lack it: the half of the
    // case that needs such a font is skipped.
    REQUIRE(font.find(U'?') != nullptr);

    letter::Canvas canvas{};
    REQUIRE(letter::render_figlet(font, "A\xC3\xA9", canvas) == takt::Status::kOk);
    CHECK(canvas.columns() == 4U);
    CHECK(canvas.rows() == 2U);
    CHECK(row_text(canvas, 0U) == std::string_view{"AA??"});
    CHECK(row_text(canvas, 1U) == std::string_view{"AA??"});
    CHECK((canvas.at(2U, 0U) == letter::Cell{U'?', letter::Rgb{255U, 255U, 255U}, letter::Rgb{}, false}));
    CHECK((canvas.at(3U, 1U) == letter::Cell{U'?', letter::Rgb{255U, 255U, 255U}, letter::Rgb{}, false}));
}

TEST_CASE(figlet_render_rejects) {
    const letter::FigletFont empty_font{};
    check_render_failure(empty_font, "a", takt::Status::kInvalidArgument);

    letter::FigletFont font{};
    REQUIRE(font.load(required_font(kTestHeight, kHardblank)) == takt::Status::kOk);
    check_render_failure(font, "", takt::Status::kInvalidArgument);
    check_render_failure(font, "a\tb", takt::Status::kInvalidArgument);
    check_render_failure(font, "a\xFF", takt::Status::kInvalidArgument);

    const std::string long_text(600U, 'A');
    check_render_failure(font, long_text, takt::Status::kResourceLimit);
}

TEST_CASE(figlet_load_file) {
    const std::string font_text{required_font(kTestHeight, kHardblank)};
    const test::TempDirectory directory{};
    REQUIRE(directory.valid());
    const std::string path{directory.entry("font.flf")};
    const std::vector<std::uint8_t> bytes{bytes_of(font_text)};
    REQUIRE(takt::write_file(path.c_str(), bytes, 0x1A4U) == takt::Status::kOk);

    letter::FigletFont font{};
    REQUIRE(font.load_file(path.c_str()) == takt::Status::kOk);
    CHECK(font.height() == kTestHeight);
    const letter::FigletGlyph* a{font.find(U'A')};
    REQUIRE(a != nullptr);
    REQUIRE(a->rows.size() == 2U);
    CHECK(a->rows[0U] == std::u32string{U"AA"});
    CHECK(a->rows[1U] == std::u32string{U"AA"});

    const std::string missing_path{directory.entry("missing.flf")};
    CHECK(font.load_file(missing_path.c_str()) == takt::Status::kNotFound);
    CHECK(font.empty());
    CHECK(font.load_file(nullptr) == takt::Status::kInvalidArgument);
    CHECK(font.empty());
}
