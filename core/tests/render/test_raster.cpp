// Tests of letter/render/raster.hpp: the art drawn as pixels.
#include <array>
#include <cstdint>

#include "letter/image/color.hpp"
#include "letter/image/image.hpp"
#include "letter/limits.hpp"
#include "letter/render/canvas.hpp"
#include "letter/render/raster.hpp"
#include "letter/text/banner.hpp"
#include "takt/core/status.hpp"
#include "test_framework.hpp"

static_assert((letter::kRasterCellWidth * 2U) == letter::kRasterCellHeight, "a cell's aspect is 0.5");

namespace {

constexpr letter::Rgba kRed{200U, 0U, 0U, 255U};
constexpr letter::Rgba kBlue{0U, 0U, 200U, 255U};
constexpr letter::Rgba kBlack{0U, 0U, 0U, 255U};

letter::Canvas make_canvas(const std::uint32_t columns, const std::uint32_t rows) noexcept {
    letter::Canvas canvas{};
    static_cast<void>(canvas.reset(columns, rows));
    return canvas;
}

letter::Canvas make_glyph_canvas(const char32_t glyph, const letter::Rgb foreground,
                                   const bool has_background = false,
                                   const letter::Rgb background = letter::Rgb{}) noexcept {
    letter::Canvas canvas{make_canvas(1U, 1U)};
    canvas.at(0U, 0U) = letter::Cell{glyph, foreground, background, has_background};
    return canvas;
}

std::uint32_t count_color(const letter::Image& image, const letter::Rgba color) noexcept {
    std::uint32_t count{0U};
    for (std::uint32_t y{0U}; y < image.height(); ++y) {
        for (std::uint32_t x{0U}; x < image.width(); ++x) {
            if (image.pixel(x, y) == color) {
                ++count;
            }
        }
    }
    return count;
}

bool half_block_pixel_is_on(const char32_t glyph, const std::uint32_t x, const std::uint32_t y) noexcept {
    bool on{false};
    if (glyph == U'\u2580') {
        on = y < 6U;
    } else if (glyph == U'\u2584') {
        on = y >= 6U;
    } else if (glyph == U'\u258C') {
        on = x < 3U;
    } else {
        on = x >= 3U;
    }
    return on;
}

bool font_pixel_is_on(const char32_t glyph, const std::uint32_t x, const std::uint32_t y) noexcept {
    bool on{false};
    if ((x < letter::kFontWidth) && (y >= 2U) && (y < (2U + letter::kFontHeight))) {
        const letter::GlyphRows rows{letter::font_glyph(glyph)};
        on = (((static_cast<std::uint32_t>(rows[y - 2U]) >> (4U - x)) & 1U) != 0U);
    }
    return on;
}

}  // namespace

TEST_CASE(raster_contract_bad_arguments) {
    letter::Image image{};
    REQUIRE(image.reset(1U, 1U, letter::Rgba{}) == takt::Status::kOk);
    const letter::Canvas empty{};
    CHECK(letter::rasterize(empty, letter::RasterOptions{}, image) == takt::Status::kInvalidArgument);
    CHECK(image.empty());

    letter::Canvas canvas{};
    REQUIRE(canvas.reset(2U, 1U) == takt::Status::kOk);
    letter::RasterOptions options{};
    options.scale = 0U;
    CHECK(letter::rasterize(canvas, options, image) == takt::Status::kInvalidArgument);
    options.scale = letter::kMaxRasterScale + 1U;
    CHECK(letter::rasterize(canvas, options, image) == takt::Status::kInvalidArgument);
    CHECK(image.empty());
}

TEST_CASE(raster_size_and_alpha) {
    const letter::Canvas canvas{make_canvas(3U, 2U)};
    letter::Image image{};
    REQUIRE(letter::rasterize(canvas, letter::RasterOptions{}, image) == takt::Status::kOk);
    REQUIRE(image.width() == 18U);
    REQUIRE(image.height() == 24U);
    for (std::uint32_t y{0U}; y < image.height(); ++y) {
        for (std::uint32_t x{0U}; x < image.width(); ++x) {
            CHECK((image.pixel(x, y) == letter::Rgba{0U, 0U, 0U, 255U}));
        }
    }

    letter::RasterOptions options{};
    options.scale = 2U;
    REQUIRE(letter::rasterize(canvas, options, image) == takt::Status::kOk);
    CHECK(image.width() == 36U);
    CHECK(image.height() == 48U);
    CHECK((image.pixel(35U, 47U) == letter::Rgba{0U, 0U, 0U, 255U}));
}

TEST_CASE(raster_space_uses_options_background) {
    const letter::Canvas canvas{make_canvas(1U, 1U)};
    letter::RasterOptions options{};
    options.background = letter::Rgb{10U, 20U, 30U};
    letter::Image image{};
    REQUIRE(letter::rasterize(canvas, options, image) == takt::Status::kOk);
    REQUIRE(image.width() == 6U);
    REQUIRE(image.height() == 12U);
    for (std::uint32_t y{0U}; y < image.height(); ++y) {
        for (std::uint32_t x{0U}; x < image.width(); ++x) {
            CHECK((image.pixel(x, y) == letter::Rgba{10U, 20U, 30U, 255U}));
        }
    }
}

TEST_CASE(raster_full_block) {
    const letter::Canvas canvas{make_glyph_canvas(U'\u2588', letter::Rgb{200U, 0U, 0U})};
    letter::Image image{};
    REQUIRE(letter::rasterize(canvas, letter::RasterOptions{}, image) == takt::Status::kOk);
    REQUIRE(image.width() == 6U);
    REQUIRE(image.height() == 12U);
    for (std::uint32_t y{0U}; y < image.height(); ++y) {
        for (std::uint32_t x{0U}; x < image.width(); ++x) {
            CHECK(image.pixel(x, y) == kRed);
        }
    }
}

TEST_CASE(raster_half_blocks) {
    constexpr std::array<char32_t, 4U> kGlyphs{U'\u2580', U'\u2584', U'\u258C', U'\u2590'};
    for (const char32_t glyph : kGlyphs) {
        const letter::Canvas canvas{
            make_glyph_canvas(glyph, letter::Rgb{200U, 0U, 0U}, true, letter::Rgb{0U, 0U, 200U})};
        letter::Image image{};
        REQUIRE(letter::rasterize(canvas, letter::RasterOptions{}, image) == takt::Status::kOk);
        REQUIRE(image.width() == 6U);
        REQUIRE(image.height() == 12U);
        for (std::uint32_t y{0U}; y < image.height(); ++y) {
            for (std::uint32_t x{0U}; x < image.width(); ++x) {
                const letter::Rgba expected{half_block_pixel_is_on(glyph, x, y) ? kRed : kBlue};
                CHECK(image.pixel(x, y) == expected);
            }
        }
    }
}

TEST_CASE(raster_shades) {
    letter::RasterOptions options{};
    options.background = letter::Rgb{0U, 0U, 0U};

    const letter::Canvas light{make_glyph_canvas(U'\u2591', letter::Rgb{200U, 0U, 0U})};
    letter::Image image{};
    REQUIRE(letter::rasterize(light, options, image) == takt::Status::kOk);
    CHECK(count_color(image, kRed) == 18U);
    CHECK(image.pixel(0U, 0U) == kRed);
    CHECK(image.pixel(1U, 0U) == kBlack);
    CHECK(image.pixel(0U, 1U) == kBlack);
    CHECK(image.pixel(1U, 1U) == kBlack);

    const letter::Canvas medium{make_glyph_canvas(U'\u2592', letter::Rgb{200U, 0U, 0U})};
    REQUIRE(letter::rasterize(medium, options, image) == takt::Status::kOk);
    CHECK(count_color(image, kRed) == 36U);
    CHECK(image.pixel(0U, 0U) == kRed);
    CHECK(image.pixel(1U, 0U) == kBlack);
    CHECK(image.pixel(1U, 1U) == kRed);

    const letter::Canvas dark{make_glyph_canvas(U'\u2593', letter::Rgb{200U, 0U, 0U})};
    REQUIRE(letter::rasterize(dark, options, image) == takt::Status::kOk);
    CHECK(count_color(image, kRed) == 54U);
    CHECK(image.pixel(1U, 1U) == kBlack);
    CHECK(image.pixel(0U, 0U) == kRed);
    CHECK(image.pixel(1U, 0U) == kRed);
}

TEST_CASE(raster_braille) {
    const letter::RasterOptions options{};

    const letter::Canvas top_left{make_glyph_canvas(U'\u2801', letter::Rgb{200U, 0U, 0U})};
    letter::Image image{};
    REQUIRE(letter::rasterize(top_left, options, image) == takt::Status::kOk);
    CHECK(count_color(image, kRed) == 4U);
    for (std::uint32_t y{0U}; y < image.height(); ++y) {
        for (std::uint32_t x{0U}; x < image.width(); ++x) {
            const bool on{(x < 2U) && (y < 2U)};
            CHECK(image.pixel(x, y) == (on ? kRed : kBlack));
        }
    }

    const letter::Canvas bottom_right{make_glyph_canvas(U'\u2880', letter::Rgb{200U, 0U, 0U})};
    REQUIRE(letter::rasterize(bottom_right, options, image) == takt::Status::kOk);
    CHECK(count_color(image, kRed) == 4U);
    for (std::uint32_t y{0U}; y < image.height(); ++y) {
        for (std::uint32_t x{0U}; x < image.width(); ++x) {
            const bool on{(x >= 3U) && (x <= 4U) && (y >= 9U) && (y <= 10U)};
            CHECK(image.pixel(x, y) == (on ? kRed : kBlack));
        }
    }

    const letter::Canvas full{make_glyph_canvas(U'\u28FF', letter::Rgb{200U, 0U, 0U})};
    REQUIRE(letter::rasterize(full, options, image) == takt::Status::kOk);
    CHECK(count_color(image, kRed) == 32U);
    CHECK(image.pixel(0U, 0U) == kRed);
    CHECK(image.pixel(4U, 10U) == kRed);
    CHECK(image.pixel(1U, 4U) == kRed);
    CHECK(image.pixel(2U, 0U) == kBlack);
    CHECK(image.pixel(5U, 0U) == kBlack);
    CHECK(image.pixel(0U, 2U) == kBlack);
    CHECK(image.pixel(0U, 11U) == kBlack);

    const letter::Canvas none{make_glyph_canvas(U'\u2800', letter::Rgb{200U, 0U, 0U})};
    REQUIRE(letter::rasterize(none, options, image) == takt::Status::kOk);
    CHECK(count_color(image, kRed) == 0U);
}

TEST_CASE(raster_ascii_letters) {
    constexpr std::array<char32_t, 3U> kLetters{U'A', U'@', U'g'};
    for (const char32_t letter : kLetters) {
        const letter::Canvas canvas{make_glyph_canvas(letter, letter::Rgb{200U, 0U, 0U})};
        letter::Image image{};
        REQUIRE(letter::rasterize(canvas, letter::RasterOptions{}, image) == takt::Status::kOk);
        REQUIRE(image.width() == 6U);
        REQUIRE(image.height() == 12U);
        for (std::uint32_t y{0U}; y < image.height(); ++y) {
            for (std::uint32_t x{0U}; x < image.width(); ++x) {
                const letter::Rgba expected{font_pixel_is_on(letter, x, y) ? kRed : kBlack};
                CHECK(image.pixel(x, y) == expected);
            }
        }
        for (std::uint32_t y{0U}; y < image.height(); ++y) {
            CHECK(image.pixel(5U, y) == kBlack);
        }
        constexpr std::array<std::uint32_t, 5U> kBlankRows{0U, 1U, 9U, 10U, 11U};
        for (const std::uint32_t row : kBlankRows) {
            for (std::uint32_t x{0U}; x < image.width(); ++x) {
                CHECK(image.pixel(x, row) == kBlack);
            }
        }
    }

    const letter::Canvas space{make_glyph_canvas(U' ', letter::Rgb{200U, 0U, 0U})};
    letter::Image image{};
    REQUIRE(letter::rasterize(space, letter::RasterOptions{}, image) == takt::Status::kOk);
    CHECK(count_color(image, kRed) == 0U);
}

TEST_CASE(raster_other_code_points_are_question_marks) {
    const letter::Canvas question{make_glyph_canvas(U'?', letter::Rgb{200U, 0U, 0U})};
    letter::Image expected{};
    REQUIRE(letter::rasterize(question, letter::RasterOptions{}, expected) == takt::Status::kOk);

    constexpr std::array<char32_t, 3U> kGlyphs{U'\u4E00', U'\u0007', static_cast<char32_t>(0x110000U)};
    for (const char32_t glyph : kGlyphs) {
        const letter::Canvas canvas{make_glyph_canvas(glyph, letter::Rgb{200U, 0U, 0U})};
        letter::Image image{};
        REQUIRE(letter::rasterize(canvas, letter::RasterOptions{}, image) == takt::Status::kOk);
        CHECK(image == expected);
    }
}

TEST_CASE(raster_scale) {
    const letter::Canvas canvas{
        make_glyph_canvas(U'\u2580', letter::Rgb{200U, 0U, 0U}, true, letter::Rgb{0U, 0U, 200U})};
    letter::RasterOptions options{};
    options.scale = 3U;
    letter::Image image{};
    REQUIRE(letter::rasterize(canvas, options, image) == takt::Status::kOk);
    REQUIRE(image.width() == 18U);
    REQUIRE(image.height() == 36U);
    CHECK(image.pixel(17U, 17U) == kRed);
    CHECK(image.pixel(0U, 18U) == kBlue);
    CHECK(image.pixel(0U, 0U) == kRed);
    CHECK(image.pixel(17U, 35U) == kBlue);
}

TEST_CASE(raster_without_color) {
    const letter::Canvas canvas{
        make_glyph_canvas(U'\u2580', letter::Rgb{200U, 0U, 0U}, true, letter::Rgb{0U, 0U, 200U})};
    letter::RasterOptions options{};
    options.color = false;
    options.ink = letter::Rgb{1U, 2U, 3U};
    options.background = letter::Rgb{4U, 5U, 6U};
    letter::Image image{};
    REQUIRE(letter::rasterize(canvas, options, image) == takt::Status::kOk);
    REQUIRE(image.width() == 6U);
    REQUIRE(image.height() == 12U);
    for (std::uint32_t y{0U}; y < image.height(); ++y) {
        for (std::uint32_t x{0U}; x < image.width(); ++x) {
            const letter::Rgba expected{(y < 6U) ? letter::Rgba{1U, 2U, 3U, 255U}
                                                  : letter::Rgba{4U, 5U, 6U, 255U}};
            CHECK(image.pixel(x, y) == expected);
        }
    }
}

TEST_CASE(raster_cell_positions) {
    letter::Canvas canvas{make_canvas(2U, 2U)};
    canvas.at(1U, 1U) = letter::Cell{U'\u2588', letter::Rgb{200U, 0U, 0U}};
    letter::Image image{};
    REQUIRE(letter::rasterize(canvas, letter::RasterOptions{}, image) == takt::Status::kOk);
    REQUIRE(image.width() == 12U);
    REQUIRE(image.height() == 24U);
    CHECK(image.pixel(6U, 12U) == kRed);
    CHECK(image.pixel(11U, 23U) == kRed);
    CHECK(image.pixel(5U, 11U) == kBlack);
    CHECK(image.pixel(5U, 12U) == kBlack);
    CHECK(image.pixel(6U, 11U) == kBlack);
}

TEST_CASE(raster_too_large) {
    const letter::Canvas canvas{make_canvas(letter::kMaxCanvasSide, letter::kMaxCanvasSide)};
    letter::Image image{};

    letter::RasterOptions options{};
    REQUIRE(image.reset(1U, 1U, letter::Rgba{}) == takt::Status::kOk);
    CHECK(letter::rasterize(canvas, options, image) == takt::Status::kResourceLimit);
    CHECK(image.empty());

    options.scale = letter::kMaxRasterScale;
    REQUIRE(image.reset(1U, 1U, letter::Rgba{}) == takt::Status::kOk);
    CHECK(letter::rasterize(canvas, options, image) == takt::Status::kResourceLimit);
    CHECK(image.empty());
}
