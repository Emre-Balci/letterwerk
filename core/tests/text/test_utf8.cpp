#include <array>
#include <cstddef>
#include <string>
#include <string_view>

#include "letter/text/utf8.hpp"
#include "takt/core/status.hpp"
#include "test_framework.hpp"

namespace {

std::string encode(const char32_t code_point) noexcept {
    std::string text{};
    static_cast<void>(letter::append_utf8(code_point, text));
    return text;
}

}  // namespace

TEST_CASE(utf8_append_encodes_one_to_four_bytes) {
    CHECK(encode(U'A') == std::string_view{"A"});
    CHECK(encode(0xE9U) == std::string_view{"\xC3\xA9"});
    CHECK(encode(0x20ACU) == std::string_view{"\xE2\x82\xAC"});
    CHECK(encode(0x2588U) == std::string_view{"\xE2\x96\x88"});
    CHECK(encode(0x1F600U) == std::string_view{"\xF0\x9F\x98\x80"});
    CHECK(encode(0x10FFFFU) == std::string_view{"\xF4\x8F\xBF\xBF"});
    CHECK(encode(0x7FU) == std::string_view{"\x7F"});
    CHECK(encode(0x80U) == std::string_view{"\xC2\x80"});
    CHECK(encode(0x7FFU) == std::string_view{"\xDF\xBF"});
    CHECK(encode(0x800U) == std::string_view{"\xE0\xA0\x80"});
    CHECK(encode(0xFFFFU) == std::string_view{"\xEF\xBF\xBF"});
    CHECK(encode(0x10000U) == std::string_view{"\xF0\x90\x80\x80"});
}

TEST_CASE(utf8_append_rejects_what_is_not_a_scalar_value) {
    std::string text{"x"};
    CHECK(letter::append_utf8(0xD800U, text) == takt::Status::kInvalidArgument);
    CHECK(letter::append_utf8(0xDFFFU, text) == takt::Status::kInvalidArgument);
    CHECK(letter::append_utf8(0x110000U, text) == takt::Status::kInvalidArgument);
    CHECK(text == std::string_view{"x"});
    CHECK(letter::is_scalar_value(0xD7FFU));
    CHECK(letter::is_scalar_value(0xE000U));
    CHECK(!letter::is_scalar_value(0xDC00U));
}

TEST_CASE(utf8_next_code_point_walks_the_text) {
    // 'A', U+00E9, U+20AC, U+1F600: 1, 2, 3 and 4 bytes.
    constexpr std::string_view kText{"A\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80"};
    std::size_t offset{0U};
    takt::Result<char32_t> code_point{letter::next_code_point(kText, offset)};
    CHECK(code_point.has_value() && (code_point.value() == U'A') && (offset == 1U));
    code_point = letter::next_code_point(kText, offset);
    CHECK(code_point.has_value() && (code_point.value() == 0xE9U) && (offset == 3U));
    code_point = letter::next_code_point(kText, offset);
    CHECK(code_point.has_value() && (code_point.value() == 0x20ACU) && (offset == 6U));
    code_point = letter::next_code_point(kText, offset);
    CHECK(code_point.has_value() && (code_point.value() == 0x1F600U) && (offset == 10U));
    code_point = letter::next_code_point(kText, offset);
    CHECK(code_point.status() == takt::Status::kOutOfRange);
    CHECK(offset == 10U);
}

TEST_CASE(utf8_next_code_point_rejects_malformed_sequences) {
    constexpr std::array<std::string_view, 12U> kMalformed{{
        "\x80",              // a continuation byte first
        "\xBF",              // another one
        "\xC0\x80",          // overlong U+0000
        "\xC1\xBF",          // overlong U+007F
        "\xE0\x80\x80",      // overlong, three bytes
        "\xED\xA0\x80",      // the surrogate U+D800
        "\xF0\x80\x80\x80",  // overlong, four bytes
        "\xF4\x90\x80\x80",  // U+110000
        "\xF5\x80\x80\x80",  // a lead byte that never occurs
        "\xFF",              // another one
        "\xE2\x82",          // cut short at the end of the text
        "\xE2\x41\x41",      // a missing continuation byte
    }};
    for (const std::string_view text : kMalformed) {
        std::size_t offset{0U};
        const takt::Result<char32_t> code_point{letter::next_code_point(text, offset)};
        CHECK(code_point.status() == takt::Status::kInvalidArgument);
        CHECK(offset == 0U);
    }
}

TEST_CASE(utf8_code_point_count_and_controls) {
    const takt::Result<std::size_t> empty{letter::code_point_count(std::string_view{})};
    CHECK(empty.has_value() && (empty.value() == 0U));
    const takt::Result<std::size_t> two{letter::code_point_count("A\xC3\xA9")};
    CHECK(two.has_value() && (two.value() == 2U));
    CHECK(letter::code_point_count("A\xC3").status() == takt::Status::kInvalidArgument);
    CHECK(letter::is_control(0x0AU));
    CHECK(letter::is_control(0x00U));
    CHECK(letter::is_control(0x7FU));
    CHECK(letter::is_control(0x85U));
    CHECK(!letter::is_control(U' '));
    CHECK(!letter::is_control(0xA0U));
    CHECK(!letter::is_control(0x2588U));
}
