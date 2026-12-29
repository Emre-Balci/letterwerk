#include <cstddef>
#include <string>
#include <string_view>

#include "letter/render/ramp.hpp"
#include "letter/text/utf8.hpp"
#include "takt/core/status.hpp"
#include "test_framework.hpp"

namespace {

std::string glyphs_of(const letter::Ramp& ramp) noexcept {
    std::string text{};
    for (std::size_t index{0U}; index < ramp.size(); ++index) {
        static_cast<void>(letter::append_utf8(ramp.glyph(index), text));
    }
    return text;
}

}  // namespace

TEST_CASE(ramp_default_is_the_standard_ramp) {
    const letter::Ramp ramp{};
    CHECK(ramp.size() == 10U);
    CHECK(ramp.glyph(0U) == U' ');
    CHECK(ramp.glyph(9U) == U'@');
    CHECK(glyphs_of(ramp) == std::string_view{" .:-=+*#%@"});
    CHECK(glyphs_of(ramp) == letter::kRamps[0U].glyphs);
    CHECK(letter::kRamps[0U].name == std::string_view{"standard"});
}

TEST_CASE(ramp_assign_reads_utf8_glyphs) {
    letter::Ramp ramp{};
    REQUIRE(ramp.assign("ab") == takt::Status::kOk);
    CHECK(ramp.size() == 2U);
    CHECK(ramp.glyph(1U) == U'b');
    const takt::Result<std::string_view> blocks{letter::find_ramp("blocks")};
    REQUIRE(blocks.has_value());
    REQUIRE(ramp.assign(blocks.value()) == takt::Status::kOk);
    CHECK(ramp.size() == 5U);
    CHECK(ramp.glyph(0U) == U' ');
    CHECK(ramp.glyph(1U) == 0x2591U);
    CHECK(ramp.glyph(4U) == 0x2588U);
}

TEST_CASE(ramp_assign_rejects_bad_text_and_keeps_the_ramp) {
    letter::Ramp ramp{};
    REQUIRE(ramp.assign("xyz") == takt::Status::kOk);
    CHECK(ramp.assign("") == takt::Status::kInvalidArgument);
    CHECK(ramp.assign("a") == takt::Status::kInvalidArgument);
    CHECK(ramp.assign("a\tb") == takt::Status::kInvalidArgument);
    CHECK(ramp.assign("a\xFF") == takt::Status::kInvalidArgument);
    CHECK(ramp.assign("a\xC2\x85") == takt::Status::kInvalidArgument);  // U+0085, a C1 control
    CHECK(glyphs_of(ramp) == std::string_view{"xyz"});
}

TEST_CASE(ramp_assign_takes_at_most_256_glyphs) {
    letter::Ramp ramp{};
    std::string text(letter::Ramp::kMaxGlyphs, '#');
    CHECK(ramp.assign(text) == takt::Status::kOk);
    CHECK(ramp.size() == letter::Ramp::kMaxGlyphs);
    text.push_back('#');
    CHECK(ramp.assign(text) == takt::Status::kInvalidArgument);
    CHECK(ramp.size() == letter::Ramp::kMaxGlyphs);
}

TEST_CASE(ramp_every_built_in_ramp_is_valid) {
    for (const letter::NamedRamp& named : letter::kRamps) {
        letter::Ramp ramp{};
        CHECK(ramp.assign(named.glyphs) == takt::Status::kOk);
        CHECK(ramp.glyph(0U) == U' ');  // every built-in ramp starts blank
        const takt::Result<std::string_view> found{letter::find_ramp(named.name)};
        CHECK(found.has_value() && (found.value() == named.glyphs));
    }
    letter::Ramp detailed{};
    REQUIRE(detailed.assign(letter::kRamps[1U].glyphs) == takt::Status::kOk);
    CHECK(detailed.size() == 70U);
    CHECK(detailed.glyph(69U) == U'$');
    CHECK(letter::find_ramp("no-such-ramp").status() == takt::Status::kNotFound);
}
