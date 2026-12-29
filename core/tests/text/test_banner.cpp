// Tests of letter/text/banner.hpp: the built-in font and render_banner().
#include "letter/text/banner.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#include "letter/image/color.hpp"
#include "letter/render/canvas.hpp"
#include "takt/core/status.hpp"
#include "test_framework.hpp"

namespace {

[[nodiscard]] bool font_pixel(const letter::GlyphRows& glyph, const std::uint32_t column,
                              const std::uint32_t row) noexcept {
    const auto mask{static_cast<std::uint8_t>(1U << ((letter::kFontWidth - 1U) - column))};
    return (glyph[static_cast<std::size_t>(row)] & mask) != 0;
}

[[nodiscard]] letter::Cell glyph_cell(const char32_t code_point, const std::uint32_t column,
                                        const std::uint32_t row, const char32_t ink) noexcept {
    const letter::GlyphRows glyph{letter::font_glyph(code_point)};
    if (font_pixel(glyph, column, row)) {
        return letter::Cell{ink, letter::Rgb{255U, 255U, 255U}};
    }
    return letter::Cell{};
}

[[nodiscard]] letter::Cell compact_cell(const char32_t code_point, const std::uint32_t column,
                                          const std::uint32_t row) noexcept {
    const letter::GlyphRows glyph{letter::font_glyph(code_point)};
    const std::uint32_t upper_row{row * 2U};
    const std::uint32_t lower_row{upper_row + 1U};
    const bool upper{font_pixel(glyph, column, upper_row)};
    const bool lower{(lower_row < letter::kFontHeight) && font_pixel(glyph, column, lower_row)};
    if (upper && lower) {
        return letter::Cell{U'\u2588', letter::Rgb{255U, 255U, 255U}};
    }
    if (upper) {
        return letter::Cell{U'\u2580', letter::Rgb{255U, 255U, 255U}};
    }
    if (lower) {
        return letter::Cell{U'\u2584', letter::Rgb{255U, 255U, 255U}};
    }
    return letter::Cell{};
}

void check_text_draws_its_font(const std::string_view text, const char32_t code_point) noexcept {
    letter::Canvas canvas{};
    REQUIRE(letter::render_banner(text, letter::BannerOptions{}, canvas) == takt::Status::kOk);
    REQUIRE(canvas.columns() == letter::kFontWidth);
    REQUIRE(canvas.rows() == letter::kFontHeight);
    for (std::uint32_t row{0U}; row < canvas.rows(); ++row) {
        for (std::uint32_t column{0U}; column < canvas.columns(); ++column) {
            CHECK(canvas.at(column, row) == glyph_cell(code_point, column, row, U'#'));
        }
    }
}

void check_invalid_render(const std::string_view text, const letter::BannerOptions& options) noexcept {
    letter::Canvas canvas{};
    REQUIRE(canvas.reset(1U, 1U) == takt::Status::kOk);
    CHECK(letter::render_banner(text, options, canvas) == takt::Status::kInvalidArgument);
    CHECK(canvas.empty());
}

}  // namespace

TEST_CASE(banner_rejects_empty_text) {
    letter::Canvas canvas{};
    REQUIRE(canvas.reset(1U, 1U) == takt::Status::kOk);
    CHECK(letter::render_banner("", letter::BannerOptions{}, canvas) == takt::Status::kInvalidArgument);
    CHECK(canvas.empty());
}

TEST_CASE(banner_font_covers_printable_ascii) {
    for (std::uint32_t value{0x21U}; value <= 0x7EU; ++value) {
        const letter::GlyphRows glyph{letter::font_glyph(static_cast<char32_t>(value))};
        bool any{false};
        for (const std::uint8_t row : glyph) {
            const std::uint32_t bits{static_cast<std::uint32_t>(row)};
            CHECK((bits & 0xE0U) == 0U);
            any = any || (bits != 0U);
        }
        CHECK(any);
    }
    const letter::GlyphRows space{letter::font_glyph(U' ')};
    for (const std::uint8_t row : space) {
        CHECK(static_cast<std::uint32_t>(row) == 0U);
    }
}

TEST_CASE(banner_font_letters_are_distinct) {
    for (std::uint32_t first{0x20U}; first <= 0x7EU; ++first) {
        for (std::uint32_t second{first + 1U}; second <= 0x7EU; ++second) {
            CHECK(letter::font_glyph(static_cast<char32_t>(first)) !=
                  letter::font_glyph(static_cast<char32_t>(second)));
        }
    }
}

TEST_CASE(banner_unknown_code_points_draw_a_question_mark) {
    const letter::GlyphRows question{letter::font_glyph(U'?')};
    CHECK(letter::font_glyph(static_cast<char32_t>(0xE9U)) == question);
    CHECK(letter::font_glyph(static_cast<char32_t>(0x2588U)) == question);
    CHECK(letter::font_glyph(static_cast<char32_t>(0x1F600U)) == question);
}

TEST_CASE(banner_draws_the_font) {
    check_text_draws_its_font("A", U'A');
    check_text_draws_its_font("z", U'z');
    check_text_draws_its_font("7", U'7');
}

TEST_CASE(banner_spacing_and_lines) {
    letter::BannerOptions options{};
    letter::Canvas canvas{};

    options.spacing = 1U;
    REQUIRE(letter::render_banner("AB", options, canvas) == takt::Status::kOk);
    REQUIRE(canvas.columns() == 11U);
    REQUIRE(canvas.rows() == 7U);
    for (std::uint32_t row{0U}; row < canvas.rows(); ++row) {
        CHECK(canvas.at(5U, row) == letter::Cell{});
    }

    options.spacing = 0U;
    REQUIRE(letter::render_banner("AB", options, canvas) == takt::Status::kOk);
    CHECK(canvas.columns() == 10U);
    CHECK(canvas.rows() == 7U);

    options.spacing = 3U;
    REQUIRE(letter::render_banner("AB", options, canvas) == takt::Status::kOk);
    CHECK(canvas.columns() == 13U);
    CHECK(canvas.rows() == 7U);

    options.spacing = 1U;
    REQUIRE(letter::render_banner("A\nBC", options, canvas) == takt::Status::kOk);
    REQUIRE(canvas.columns() == 11U);
    REQUIRE(canvas.rows() == 15U);
    for (std::uint32_t column{0U}; column < canvas.columns(); ++column) {
        CHECK(canvas.at(column, 7U) == letter::Cell{});
    }
    for (std::uint32_t row{0U}; row < letter::kFontHeight; ++row) {
        for (std::uint32_t column{0U}; column < letter::kFontWidth; ++column) {
            CHECK(canvas.at(column, row) == glyph_cell(U'A', column, row, U'#'));
        }
    }

    REQUIRE(letter::render_banner("A\n", options, canvas) == takt::Status::kOk);
    CHECK(canvas.columns() == 5U);
    CHECK(canvas.rows() == 7U);

    REQUIRE(letter::render_banner("A\n\nB", options, canvas) == takt::Status::kOk);
    CHECK(canvas.columns() == 5U);
    CHECK(canvas.rows() == 23U);
}

TEST_CASE(banner_ink) {
    letter::BannerOptions options{};
    letter::Canvas canvas{};

    options.ink = U'@';
    REQUIRE(letter::render_banner("I", options, canvas) == takt::Status::kOk);
    for (std::uint32_t row{0U}; row < canvas.rows(); ++row) {
        for (std::uint32_t column{0U}; column < canvas.columns(); ++column) {
            CHECK(canvas.at(column, row) == glyph_cell(U'I', column, row, U'@'));
        }
    }

    options.ink = static_cast<char32_t>(0x2588U);
    REQUIRE(letter::render_banner("I", options, canvas) == takt::Status::kOk);
    for (std::uint32_t row{0U}; row < canvas.rows(); ++row) {
        for (std::uint32_t column{0U}; column < canvas.columns(); ++column) {
            CHECK(canvas.at(column, row) == glyph_cell(U'I', column, row, static_cast<char32_t>(0x2588U)));
        }
    }
}

TEST_CASE(banner_compact) {
    letter::BannerOptions options{};
    options.compact = true;
    letter::Canvas canvas{};

    REQUIRE(letter::render_banner("A", options, canvas) == takt::Status::kOk);
    REQUIRE(canvas.columns() == 5U);
    REQUIRE(canvas.rows() == 4U);
    for (std::uint32_t row{0U}; row < canvas.rows(); ++row) {
        for (std::uint32_t column{0U}; column < canvas.columns(); ++column) {
            CHECK(canvas.at(column, row) == compact_cell(U'A', column, row));
        }
    }

    REQUIRE(letter::render_banner("A\nB", options, canvas) == takt::Status::kOk);
    CHECK(canvas.columns() == 5U);
    CHECK(canvas.rows() == 9U);
}

TEST_CASE(banner_rejects_bad_input) {
    check_invalid_render("", letter::BannerOptions{});
    check_invalid_render("a\tb", letter::BannerOptions{});
    check_invalid_render("a\xFF", letter::BannerOptions{});

    letter::BannerOptions options{};
    options.ink = static_cast<char32_t>(0x0AU);
    check_invalid_render("A", options);

    options = letter::BannerOptions{};
    options.ink = static_cast<char32_t>(0xD800U);
    check_invalid_render("A", options);

    options = letter::BannerOptions{};
    options.spacing = 9U;
    check_invalid_render("A", options);

    const std::string wide(171U, 'W');  // 171 × 5 + 170 = 1025 columns
    letter::Canvas canvas{};
    CHECK(letter::render_banner(wide, letter::BannerOptions{}, canvas) == takt::Status::kResourceLimit);
    CHECK(canvas.empty());
}
