#include <string>
#include <string_view>

#include "letter/limits.hpp"
#include "letter/render/canvas.hpp"
#include "takt/core/status.hpp"
#include "test_framework.hpp"

TEST_CASE(canvas_reset_holds_blank_cells) {
    letter::Canvas canvas{};
    CHECK(canvas.empty());
    REQUIRE(canvas.reset(4U, 2U) == takt::Status::kOk);
    CHECK(canvas.columns() == 4U);
    CHECK(canvas.rows() == 2U);
    CHECK(canvas.at(3U, 1U) == letter::Cell{});
    CHECK(canvas.at(3U, 1U).glyph == U' ');
    CHECK(letter::is_blank(canvas.at(0U, 0U)));
}

TEST_CASE(canvas_reset_checks_its_limits) {
    letter::Canvas canvas{};
    REQUIRE(canvas.reset(2U, 2U) == takt::Status::kOk);
    CHECK(canvas.reset(0U, 1U) == takt::Status::kInvalidArgument);
    CHECK(canvas.empty());
    CHECK(canvas.reset(letter::kMaxCanvasSide + 1U, 1U) == takt::Status::kResourceLimit);
    CHECK(canvas.empty());
    CHECK(canvas.reset(1U, letter::kMaxCanvasSide + 1U) == takt::Status::kResourceLimit);
    CHECK(canvas.reset(letter::kMaxCanvasSide, letter::kMaxCanvasSide) == takt::Status::kOk);
    canvas.clear();
    CHECK(canvas.empty());
}

TEST_CASE(canvas_cells_compare_and_blank) {
    letter::Cell cell{};
    CHECK(letter::is_blank(cell));
    cell.has_background = true;
    CHECK(!letter::is_blank(cell));
    CHECK(cell != letter::Cell{});
    letter::Cell glyph{};
    glyph.glyph = U'A';
    CHECK(!letter::is_blank(glyph));
    letter::Cell colored{};
    colored.foreground = letter::Rgb{1U, 2U, 3U};
    CHECK(letter::is_blank(colored));  // a space shows no foreground
    CHECK(colored != letter::Cell{});
}

TEST_CASE(canvas_append_row_glyphs_writes_utf8) {
    letter::Canvas canvas{};
    REQUIRE(canvas.reset(5U, 2U) == takt::Status::kOk);
    canvas.at(0U, 1U).glyph = U'A';
    canvas.at(1U, 1U).glyph = 0x2588U;  // full block, three bytes
    canvas.at(2U, 1U).glyph = 0x0AU;    // a control character
    canvas.at(3U, 1U).glyph = 0xD800U;  // not a scalar value
    std::string text{"<"};
    letter::append_row_glyphs(canvas, 1U, text);
    CHECK(text == std::string_view{"<A\xE2\x96\x88?? "});
    std::string first{};
    letter::append_row_glyphs(canvas, 0U, first);
    CHECK(first == std::string_view{"     "});
}
