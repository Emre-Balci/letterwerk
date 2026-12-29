#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <string_view>
#include <vector>

#include "letter/codec/pnm.hpp"
#include "letter/image/image.hpp"
#include "takt/containers/span.hpp"
#include "takt/core/status.hpp"
#include "test_framework.hpp"

namespace {

std::vector<std::uint8_t> bytes_of(const std::string_view text) noexcept {
    std::vector<std::uint8_t> data{};
    data.reserve(text.size());
    for (const char character : text) {
        data.push_back(static_cast<std::uint8_t>(character));
    }
    return data;
}

void append(std::vector<std::uint8_t>& data, const std::initializer_list<std::uint8_t> values) noexcept {
    data.insert(data.end(), values);
}

std::vector<std::uint8_t> make_data(const std::string_view header,
                                    const std::initializer_list<std::uint8_t> raster = {}) noexcept {
    std::vector<std::uint8_t> data{bytes_of(header)};
    append(data, raster);
    return data;
}

void check_invalid(const std::vector<std::uint8_t>& data) noexcept {
    letter::Image image{};
    REQUIRE(image.reset(1U, 1U, letter::Rgba{}) == takt::Status::kOk);
    CHECK(letter::decode_pnm(data, image) == takt::Status::kInvalidArgument);
    CHECK(image.empty());
}

void check_resource_limit(const std::vector<std::uint8_t>& data) noexcept {
    letter::Image image{};
    REQUIRE(image.reset(1U, 1U, letter::Rgba{}) == takt::Status::kOk);
    CHECK(letter::decode_pnm(data, image) == takt::Status::kResourceLimit);
    CHECK(image.empty());
}

}  // namespace

TEST_CASE(pnm_rejects_empty_data) {
    const std::vector<std::uint8_t> data{};
    letter::Image image{};
    REQUIRE(image.reset(1U, 1U, letter::Rgba{}) == takt::Status::kOk);
    CHECK(letter::decode_pnm(data, image) == takt::Status::kInvalidArgument);
    CHECK(image.empty());
}

TEST_CASE(pnm_p6_binary_pixels) {
    const std::vector<std::uint8_t> data{make_data("P6\n2 1\n255\n", {255U, 0U, 0U, 0U, 0U, 255U})};
    letter::Image image{};
    REQUIRE(letter::decode_pnm(data, image) == takt::Status::kOk);
    CHECK(image.width() == 2U);
    CHECK(image.height() == 1U);
    CHECK((image.pixel(0U, 0U) == letter::Rgba{255U, 0U, 0U, 255U}));
    CHECK((image.pixel(1U, 0U) == letter::Rgba{0U, 0U, 255U, 255U}));
}

TEST_CASE(pnm_p3_text_with_comments) {
    const std::vector<std::uint8_t> data{
        bytes_of("P3\n# made for letterwerk\n2 1 # size\n255\n255 0 0\t0 255 0\n")};
    letter::Image image{};
    REQUIRE(letter::decode_pnm(data, image) == takt::Status::kOk);
    CHECK(image.width() == 2U);
    CHECK(image.height() == 1U);
    CHECK((image.pixel(0U, 0U) == letter::Rgba{255U, 0U, 0U, 255U}));
    CHECK((image.pixel(1U, 0U) == letter::Rgba{0U, 255U, 0U, 255U}));
}

TEST_CASE(pnm_p5_gray) {
    const std::vector<std::uint8_t> data{make_data("P5\n2 1\n255\n", {0U, 200U})};
    letter::Image image{};
    REQUIRE(letter::decode_pnm(data, image) == takt::Status::kOk);
    CHECK((image.pixel(0U, 0U) == letter::Rgba{0U, 0U, 0U, 255U}));
    CHECK((image.pixel(1U, 0U) == letter::Rgba{200U, 200U, 200U, 255U}));
}

TEST_CASE(pnm_p2_scales_maxval) {
    const std::vector<std::uint8_t> data{bytes_of("P2\n4 1\n3\n0 1 2 3\n")};
    letter::Image image{};
    REQUIRE(letter::decode_pnm(data, image) == takt::Status::kOk);
    CHECK((image.pixel(0U, 0U) == letter::Rgba{0U, 0U, 0U, 255U}));
    CHECK((image.pixel(1U, 0U) == letter::Rgba{85U, 85U, 85U, 255U}));
    CHECK((image.pixel(2U, 0U) == letter::Rgba{170U, 170U, 170U, 255U}));
    CHECK((image.pixel(3U, 0U) == letter::Rgba{255U, 255U, 255U, 255U}));
}

TEST_CASE(pnm_p1_needs_no_whitespace) {
    const std::array<std::string_view, 2U> inputs{std::string_view{"P1\n3 1\n101"},
                                                  std::string_view{"P1 3 1 1 0 1"}};
    for (const std::string_view text : inputs) {
        const std::vector<std::uint8_t> data{bytes_of(text)};
        letter::Image image{};
        REQUIRE(letter::decode_pnm(data, image) == takt::Status::kOk);
        CHECK(image.width() == 3U);
        CHECK(image.height() == 1U);
        CHECK((image.pixel(0U, 0U) == letter::Rgba{0U, 0U, 0U, 255U}));
        CHECK((image.pixel(1U, 0U) == letter::Rgba{255U, 255U, 255U, 255U}));
        CHECK((image.pixel(2U, 0U) == letter::Rgba{0U, 0U, 0U, 255U}));
    }
}

TEST_CASE(pnm_p4_packs_bits_msb_first) {
    const std::vector<std::uint8_t> data{make_data("P4\n10 2\n", {0x80U, 0x40U, 0x00U, 0xFFU})};
    letter::Image image{};
    REQUIRE(letter::decode_pnm(data, image) == takt::Status::kOk);
    CHECK(image.width() == 10U);
    CHECK(image.height() == 2U);
    CHECK((image.pixel(0U, 0U) == letter::Rgba{0U, 0U, 0U, 255U}));
    for (std::uint32_t x{1U}; x <= 8U; ++x) {
        CHECK((image.pixel(x, 0U) == letter::Rgba{255U, 255U, 255U, 255U}));
    }
    CHECK((image.pixel(9U, 0U) == letter::Rgba{0U, 0U, 0U, 255U}));
    for (std::uint32_t x{0U}; x <= 7U; ++x) {
        CHECK((image.pixel(x, 1U) == letter::Rgba{255U, 255U, 255U, 255U}));
    }
    CHECK((image.pixel(8U, 1U) == letter::Rgba{0U, 0U, 0U, 255U}));
    CHECK((image.pixel(9U, 1U) == letter::Rgba{0U, 0U, 0U, 255U}));
}

TEST_CASE(pnm_16_bit_samples_are_big_endian) {
    const std::vector<std::uint8_t> wide{make_data("P5\n2 1\n65535\n", {0x80U, 0x00U, 0xFFU, 0xFFU})};
    letter::Image wide_image{};
    REQUIRE(letter::decode_pnm(wide, wide_image) == takt::Status::kOk);
    CHECK((wide_image.pixel(0U, 0U) == letter::Rgba{128U, 128U, 128U, 255U}));
    CHECK((wide_image.pixel(1U, 0U) == letter::Rgba{255U, 255U, 255U, 255U}));

    const std::vector<std::uint8_t> thousand{make_data("P5\n1 1\n1000\n", {0x01U, 0xF4U})};
    letter::Image thousand_image{};
    REQUIRE(letter::decode_pnm(thousand, thousand_image) == takt::Status::kOk);
    CHECK((thousand_image.pixel(0U, 0U) == letter::Rgba{128U, 128U, 128U, 255U}));
}

TEST_CASE(pnm_ignores_bytes_after_the_raster) {
    std::vector<std::uint8_t> data{make_data("P5\n1 1\n255\n", {7U})};
    append(data, {static_cast<std::uint8_t>('j'), static_cast<std::uint8_t>('u'),
                  static_cast<std::uint8_t>('n'), static_cast<std::uint8_t>('k')});
    letter::Image image{};
    REQUIRE(letter::decode_pnm(data, image) == takt::Status::kOk);
    CHECK((image.pixel(0U, 0U) == letter::Rgba{7U, 7U, 7U, 255U}));
}

TEST_CASE(pnm_rejects_malformed_data) {
    check_invalid(make_data("P9\n1 1\n255\n", {0U}));
    check_invalid(make_data("P61 1\n255\n", {0U, 0U, 0U}));
    check_invalid(bytes_of("P6\n1\n"));
    check_invalid(bytes_of("P6\n1 x\n255\n"));
    check_invalid(make_data("P5\n1 1\n0\n", {0U}));
    check_invalid(make_data("P5\n1 1\n65536\n", {0U, 0U}));
    check_invalid(bytes_of("P5\n0 1\n255\n"));
    check_invalid(bytes_of("P6\n99999999999 1\n255\n"));
    check_invalid(bytes_of("P2\n1 1\n15\n16\n"));
    check_invalid(bytes_of("P1\n2 1\n12\n"));
    check_invalid(bytes_of("P2\n2 1\n255\n1\n"));
    check_invalid(make_data("P6\n2 1\n255\n", {0U, 0U, 0U, 0U, 0U}));
    check_invalid(make_data("P5\n1 1\n255#c\n", {0U}));
}

TEST_CASE(pnm_rejects_pam) {
    const std::vector<std::uint8_t> data{bytes_of("P7\nWIDTH 1\n")};
    letter::Image image{};
    REQUIRE(image.reset(1U, 1U, letter::Rgba{}) == takt::Status::kOk);
    CHECK(letter::decode_pnm(data, image) == takt::Status::kNotSupported);
    CHECK(image.empty());
}

TEST_CASE(pnm_checks_the_size_before_the_raster) {
    check_resource_limit(bytes_of("P6\n40000 1\n255\n"));
    check_resource_limit(bytes_of("P5\n8193 8193\n255\n"));
    check_resource_limit(bytes_of("P5 40000 1 0\n"));
}

TEST_CASE(pnm_encode_round_trip) {
    letter::Image image{};
    REQUIRE(image.reset(3U, 2U, letter::Rgba{}) == takt::Status::kOk);
    const std::array<letter::Rgba, 6U> colors{letter::Rgba{255U, 0U, 0U, 255U},
                                                letter::Rgba{0U, 255U, 0U, 255U},
                                                letter::Rgba{0U, 0U, 255U, 255U},
                                                letter::Rgba{1U, 2U, 3U, 255U},
                                                letter::Rgba{10U, 20U, 30U, 255U},
                                                letter::Rgba{200U, 100U, 50U, 255U}};
    for (std::uint32_t y{0U}; y < 2U; ++y) {
        for (std::uint32_t x{0U}; x < 3U; ++x) {
            image.set_pixel(x, y, colors[(static_cast<std::size_t>(y) * 3U) + x]);
        }
    }
    std::vector<std::uint8_t> encoded{};
    letter::encode_ppm(image, encoded);
    const std::vector<std::uint8_t> header{bytes_of("P6\n3 2\n255\n")};
    REQUIRE(encoded.size() == 29U);
    REQUIRE(encoded.size() >= header.size());
    CHECK(std::equal(header.begin(), header.end(), encoded.begin()));
    letter::Image decoded{};
    REQUIRE(letter::decode_pnm(encoded, decoded) == takt::Status::kOk);
    CHECK(decoded == image);
}

TEST_CASE(pnm_encode_drops_alpha_and_appends) {
    letter::Image image{};
    REQUIRE(image.reset(1U, 1U, letter::Rgba{1U, 2U, 3U, 4U}) == takt::Status::kOk);
    std::vector<std::uint8_t> out{42U};
    letter::encode_ppm(image, out);
    REQUIRE(out.size() == 15U);
    CHECK(out.front() == 42U);
    letter::Image decoded{};
    const takt::Span<const std::uint8_t> encoded{out.data() + 1U, out.size() - 1U};
    REQUIRE(letter::decode_pnm(encoded, decoded) == takt::Status::kOk);
    CHECK((decoded.pixel(0U, 0U) == letter::Rgba{1U, 2U, 3U, 255U}));

    const letter::Image empty{};
    std::vector<std::uint8_t> empty_out{};
    letter::encode_ppm(empty, empty_out);
    CHECK(empty_out.empty());
}

TEST_CASE(pnm_numbers_cannot_wrap) {
    check_invalid(make_data("P5\n4294967297 1\n255\n", {0U}));
    check_resource_limit(bytes_of("P5\n4294967295 1\n255\n"));
    const std::vector<std::uint8_t> leading_zeros{make_data("P5\n00000000002 1\n255\n", {1U, 2U})};
    letter::Image image{};
    REQUIRE(letter::decode_pnm(leading_zeros, image) == takt::Status::kOk);
    CHECK(image.width() == 2U);
    CHECK(image.height() == 1U);
    CHECK((image.pixel(0U, 0U) == letter::Rgba{1U, 1U, 1U, 255U}));
    CHECK((image.pixel(1U, 0U) == letter::Rgba{2U, 2U, 2U, 255U}));
}

TEST_CASE(pnm_numbers_end_at_whitespace_or_a_comment) {
    check_invalid(bytes_of("P2 1 1 255 12x"));

    const std::vector<std::uint8_t> commented{bytes_of("P2 1 1 255 12#c")};
    letter::Image commented_image{};
    REQUIRE(letter::decode_pnm(commented, commented_image) == takt::Status::kOk);
    CHECK((commented_image.pixel(0U, 0U) == letter::Rgba{12U, 12U, 12U, 255U}));

    const std::vector<std::uint8_t> magic_comment{make_data("P6#c\n1 1\n255\n", {1U, 2U, 3U})};
    letter::Image magic_image{};
    REQUIRE(letter::decode_pnm(magic_comment, magic_image) == takt::Status::kOk);
    CHECK((magic_image.pixel(0U, 0U) == letter::Rgba{1U, 2U, 3U, 255U}));
}
