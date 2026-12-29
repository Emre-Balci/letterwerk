#include <cstdint>
#include <limits>

#include "letter/image/color.hpp"
#include "letter/image/image.hpp"
#include "letter/limits.hpp"
#include "takt/core/status.hpp"
#include "takt/numeric/float.hpp"
#include "test_framework.hpp"

namespace {

constexpr letter::Rgba kRed{255U, 0U, 0U, 255U};
constexpr letter::Rgba kBlue{0U, 0U, 255U, 255U};
constexpr letter::Rgba kFill{10U, 20U, 30U, 40U};
constexpr letter::Rgba kOther{1U, 2U, 3U, 4U};

bool near(const float actual, const float expected) noexcept {
    return takt::approx_equal(actual, expected, 1e-6F, 0.0F);
}

}  // namespace

TEST_CASE(image_check_size_limits) {
    constexpr std::uint64_t kHuge{std::numeric_limits<std::uint64_t>::max()};
    CHECK(letter::check_image_size(1U, 1U) == takt::Status::kOk);
    CHECK(letter::check_image_size(0U, 5U) == takt::Status::kInvalidArgument);
    CHECK(letter::check_image_size(5U, 0U) == takt::Status::kInvalidArgument);
    CHECK(letter::check_image_size(letter::kMaxImageSide, 1U) == takt::Status::kOk);
    CHECK(letter::check_image_size(letter::kMaxImageSide + 1U, 1U) == takt::Status::kResourceLimit);
    CHECK(letter::check_image_size(1U, letter::kMaxImageSide + 1U) == takt::Status::kResourceLimit);
    CHECK(letter::check_image_size(8192U, 8192U) == takt::Status::kOk);  // exactly kMaxImagePixels
    CHECK(letter::check_image_size(8192U, 8193U) == takt::Status::kResourceLimit);
    CHECK(letter::check_image_size(kHuge, kHuge) == takt::Status::kResourceLimit);
}

TEST_CASE(image_reset_fills_and_pixels_round_trip) {
    letter::Image image{};
    CHECK(image.empty());
    REQUIRE(image.reset(3U, 2U, kFill) == takt::Status::kOk);
    CHECK(image.width() == 3U);
    CHECK(image.height() == 2U);
    CHECK(!image.empty());
    CHECK(image.pixel(0U, 0U) == kFill);
    CHECK(image.pixel(2U, 1U) == kFill);
    image.set_pixel(1U, 1U, kOther);
    CHECK(image.pixel(1U, 1U) == kOther);
    CHECK(image.pixel(1U, 0U) == kFill);
    CHECK(image.pixel(2U, 1U) == kFill);
}

TEST_CASE(image_pixels_view_is_row_major) {
    letter::Image image{};
    CHECK(image.pixels().empty());
    REQUIRE(image.reset(3U, 2U, kFill) == takt::Status::kOk);
    REQUIRE(image.pixels().size() == 6U);
    image.pixels()[4U] = kOther;  // row 1, column 1
    CHECK(image.pixel(1U, 1U) == kOther);
    image.set_pixel(2U, 0U, kRed);
    const letter::Image& view{image};
    CHECK(view.pixels()[2U] == kRed);
    CHECK(view.pixels()[5U] == kFill);
}

TEST_CASE(image_reset_with_a_bad_size_leaves_it_empty) {
    letter::Image image{};
    REQUIRE(image.reset(2U, 2U, kFill) == takt::Status::kOk);
    CHECK(image.reset(0U, 2U, kFill) == takt::Status::kInvalidArgument);
    CHECK(image.empty());
    CHECK(image.width() == 0U);
    CHECK(image.height() == 0U);
    REQUIRE(image.reset(2U, 2U, kFill) == takt::Status::kOk);
    CHECK(image.reset(letter::kMaxImageSide + 1U, 1U, kFill) == takt::Status::kResourceLimit);
    CHECK(image.empty());
    image.clear();
    CHECK(image.empty());
}

TEST_CASE(image_equality_compares_size_and_pixels) {
    letter::Image a{};
    letter::Image b{};
    CHECK(a == b);
    REQUIRE(a.reset(2U, 1U, kRed) == takt::Status::kOk);
    CHECK(a != b);
    REQUIRE(b.reset(2U, 1U, kRed) == takt::Status::kOk);
    CHECK(a == b);
    b.set_pixel(1U, 0U, kBlue);
    CHECK(a != b);
    letter::Image c{};
    REQUIRE(c.reset(1U, 2U, kRed) == takt::Status::kOk);
    CHECK(a != c);  // the same number of pixels in another shape
}

TEST_CASE(color_defaults_and_comparisons) {
    constexpr letter::Rgba kDefault{};
    CHECK(kDefault.a == 255U);
    CHECK(kDefault.r == 0U);
    CHECK(kRed != kBlue);
    CHECK((letter::Rgb{1U, 2U, 3U} == letter::Rgb{1U, 2U, 3U}));
    CHECK((letter::Rgb{1U, 2U, 3U} != letter::Rgb{1U, 2U, 4U}));
    CHECK(kFill != kOther);
}

TEST_CASE(color_luma_is_rec709) {
    CHECK(near(letter::luma(letter::Rgb{0U, 0U, 0U}), 0.0F));
    CHECK(near(letter::luma(letter::Rgb{255U, 255U, 255U}), 1.0F));
    CHECK(letter::luma(letter::Rgb{255U, 255U, 255U}) <= 1.0F);
    CHECK(near(letter::luma(letter::Rgb{255U, 0U, 0U}), 0.2126F));
    CHECK(near(letter::luma(letter::Rgb{0U, 255U, 0U}), 0.7152F));
    CHECK(near(letter::luma(letter::Rgb{0U, 0U, 255U}), 0.0722F));
    CHECK(near(letter::luma(letter::Rgb{128U, 128U, 128U}), 128.0F / 255.0F));
    CHECK(near(letter::luma(127.5, 127.5, 127.5), 0.5F));
    CHECK(near(letter::luma(-1.0, 0.0, 0.0), 0.0F));  // clamped
    CHECK(near(letter::luma(300.0, 300.0, 300.0), 1.0F));
}
