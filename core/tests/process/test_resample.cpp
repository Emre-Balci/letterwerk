// Tests of letter/process/resample.hpp.
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

#include "letter/image/color.hpp"
#include "letter/image/image.hpp"
#include "letter/limits.hpp"
#include "letter/process/resample.hpp"
#include "letter/process/sample_grid.hpp"
#include "takt/core/status.hpp"
#include "takt/numeric/float.hpp"
#include "test_framework.hpp"

namespace {

constexpr float kTolerance{1e-5F};

[[nodiscard]] bool near(const float actual, const float expected) noexcept {
    return takt::approx_equal(actual, expected, kTolerance, 0.0F);
}

/// A picture of @p width × @p height pixels, row by row from @p pixels; empty if the count does not match.
[[nodiscard]] letter::Image make_image(const std::uint32_t width, const std::uint32_t height,
                                         const std::vector<letter::Rgba>& pixels) noexcept {
    letter::Image image{};
    const takt::Status status{image.reset(width, height, letter::Rgba{})};
    if (!takt::is_ok(status) || (pixels.size() != (static_cast<std::size_t>(width) * height))) {
        image.clear();
        return image;
    }
    for (std::uint32_t y{0U}; y < height; ++y) {
        for (std::uint32_t x{0U}; x < width; ++x) {
            image.set_pixel(x, y, pixels[(static_cast<std::size_t>(y) * width) + x]);
        }
    }
    return image;
}

void check_color(const letter::Sample& sample, const letter::Rgb expected) noexcept {
    CHECK((sample.color == expected));
}

}  // namespace

TEST_CASE(fit_rows_rejects_zero_columns) {
    std::uint32_t rows{7U};
    CHECK(letter::fit_rows(100U, 100U, 0U, letter::kDefaultCellAspect, rows) == takt::Status::kInvalidArgument);
    CHECK(rows == 7U);
}

TEST_CASE(resample_rejects_an_empty_picture) {
    const letter::Image image{};
    letter::SampleGrid grid{};
    REQUIRE(grid.reset(1U, 1U) == takt::Status::kOk);
    CHECK(letter::resample(image, 4U, 4U, grid) == takt::Status::kInvalidArgument);
    CHECK(grid.empty());
}

TEST_CASE(fit_rows_keeps_the_proportions) {
    std::uint32_t rows{0U};
    CHECK(letter::fit_rows(200U, 100U, 80U, 0.5F, rows) == takt::Status::kOk);
    CHECK(rows == 20U);
    CHECK(letter::fit_rows(100U, 100U, 80U, 0.5F, rows) == takt::Status::kOk);
    CHECK(rows == 40U);
    CHECK(letter::fit_rows(4U, 5U, 4U, 0.5F, rows) == takt::Status::kOk);
    CHECK(rows == 3U);
    CHECK(letter::fit_rows(1000U, 1U, 10U, 0.5F, rows) == takt::Status::kOk);
    CHECK(rows == 1U);
    CHECK(letter::fit_rows(1U, 1000U, 1000U, 1.0F, rows) == takt::Status::kOk);
    CHECK(rows == letter::kMaxCanvasSide);
}

TEST_CASE(fit_rows_rejects_bad_arguments) {
    std::uint32_t rows{55U};
    CHECK(letter::fit_rows(0U, 100U, 10U, 0.5F, rows) == takt::Status::kInvalidArgument);
    CHECK(rows == 55U);
    CHECK(letter::fit_rows(100U, 0U, 10U, 0.5F, rows) == takt::Status::kInvalidArgument);
    CHECK(rows == 55U);
    CHECK(letter::fit_rows(100U, 100U, letter::kMaxCanvasSide + 1U, 0.5F, rows) ==
          takt::Status::kInvalidArgument);
    CHECK(rows == 55U);
    CHECK(letter::fit_rows(100U, 100U, 10U, 0.05F, rows) == takt::Status::kInvalidArgument);
    CHECK(rows == 55U);
    CHECK(letter::fit_rows(100U, 100U, 10U, 11.0F, rows) == takt::Status::kInvalidArgument);
    CHECK(rows == 55U);
    CHECK(letter::fit_rows(100U, 100U, 10U, std::numeric_limits<float>::quiet_NaN(), rows) ==
          takt::Status::kInvalidArgument);
    CHECK(rows == 55U);
}

TEST_CASE(resample_same_size_copies_each_pixel) {
    const letter::Image image{make_image(2U, 2U, {letter::Rgba{1U, 2U, 3U, 255U},
                                                     letter::Rgba{4U, 5U, 6U, 255U},
                                                     letter::Rgba{7U, 8U, 9U, 255U},
                                                     letter::Rgba{10U, 11U, 12U, 255U}})};
    letter::SampleGrid grid{};
    REQUIRE(letter::resample(image, 2U, 2U, grid) == takt::Status::kOk);
    REQUIRE(grid.width() == 2U);
    REQUIRE(grid.height() == 2U);
    const std::array<letter::Rgb, 4U> colors{letter::Rgb{1U, 2U, 3U}, letter::Rgb{4U, 5U, 6U},
                                               letter::Rgb{7U, 8U, 9U}, letter::Rgb{10U, 11U, 12U}};
    for (std::uint32_t y{0U}; y < 2U; ++y) {
        for (std::uint32_t x{0U}; x < 2U; ++x) {
            const letter::Sample& sample{grid.at(x, y)};
            const letter::Rgb color{colors[(static_cast<std::size_t>(y) * 2U) + x]};
            check_color(sample, color);
            CHECK(near(sample.alpha, 1.0F));
            CHECK(near(sample.luminance, letter::luma(color)));
        }
    }
}

TEST_CASE(resample_averages_black_and_white) {
    const letter::Image image{make_image(2U, 1U, {letter::Rgba{0U, 0U, 0U, 255U},
                                                     letter::Rgba{255U, 255U, 255U, 255U}})};
    letter::SampleGrid grid{};
    REQUIRE(letter::resample(image, 1U, 1U, grid) == takt::Status::kOk);
    REQUIRE(!grid.empty());
    const letter::Sample& sample{grid.at(0U, 0U)};
    check_color(sample, letter::Rgb{128U, 128U, 128U});
    CHECK(near(sample.luminance, 0.5F));
    CHECK(near(sample.alpha, 1.0F));
}

TEST_CASE(resample_weights_the_colour_by_alpha) {
    const letter::Image image{make_image(2U, 1U, {letter::Rgba{255U, 0U, 0U, 255U},
                                                     letter::Rgba{0U, 255U, 0U, 0U}})};
    letter::SampleGrid grid{};
    REQUIRE(letter::resample(image, 1U, 1U, grid) == takt::Status::kOk);
    REQUIRE(!grid.empty());
    const letter::Sample& sample{grid.at(0U, 0U)};
    CHECK(near(sample.alpha, 0.5F));
    check_color(sample, letter::Rgb{255U, 0U, 0U});
    CHECK(near(sample.luminance, letter::luma(letter::Rgb{255U, 0U, 0U})));
}

TEST_CASE(resample_transparent_gives_black) {
    const letter::Image image{make_image(1U, 1U, {letter::Rgba{200U, 100U, 50U, 0U}})};
    letter::SampleGrid grid{};
    REQUIRE(letter::resample(image, 1U, 1U, grid) == takt::Status::kOk);
    REQUIRE(!grid.empty());
    const letter::Sample& sample{grid.at(0U, 0U)};
    CHECK(near(sample.alpha, 0.0F));
    check_color(sample, letter::Rgb{0U, 0U, 0U});
    CHECK(near(sample.luminance, 0.0F));
}

TEST_CASE(resample_enlarges) {
    const letter::Image image{make_image(1U, 1U, {letter::Rgba{10U, 20U, 30U, 255U}})};
    letter::SampleGrid grid{};
    REQUIRE(letter::resample(image, 3U, 2U, grid) == takt::Status::kOk);
    REQUIRE(grid.width() == 3U);
    REQUIRE(grid.height() == 2U);
    for (std::uint32_t y{0U}; y < 2U; ++y) {
        for (std::uint32_t x{0U}; x < 3U; ++x) {
            const letter::Sample& sample{grid.at(x, y)};
            check_color(sample, letter::Rgb{10U, 20U, 30U});
            CHECK(near(sample.alpha, 1.0F));
            CHECK(near(sample.luminance, letter::luma(letter::Rgb{10U, 20U, 30U})));
        }
    }
}

TEST_CASE(resample_splits_pixels_by_area) {
    const letter::Image image{make_image(3U, 1U, {letter::Rgba{0U, 0U, 0U, 255U},
                                                     letter::Rgba{255U, 255U, 255U, 255U},
                                                     letter::Rgba{0U, 0U, 0U, 255U}})};
    letter::SampleGrid grid{};
    REQUIRE(letter::resample(image, 2U, 1U, grid) == takt::Status::kOk);
    REQUIRE(grid.width() == 2U);
    for (std::uint32_t x{0U}; x < 2U; ++x) {
        const letter::Sample& sample{grid.at(x, 0U)};
        check_color(sample, letter::Rgb{85U, 85U, 85U});
        CHECK(near(sample.luminance, 85.0F / 255.0F));
        CHECK(near(sample.alpha, 1.0F));
    }
}

TEST_CASE(resample_mixes_alpha_and_area) {
    const letter::Image image{make_image(2U, 1U, {letter::Rgba{255U, 255U, 255U, 255U},
                                                     letter::Rgba{0U, 0U, 0U, 128U}})};
    letter::SampleGrid grid{};
    REQUIRE(letter::resample(image, 1U, 1U, grid) == takt::Status::kOk);
    REQUIRE(!grid.empty());
    const letter::Sample& sample{grid.at(0U, 0U)};
    const float alpha{0.5F * (1.0F + (128.0F / 255.0F))};
    const float channel{255.0F / (1.0F + (128.0F / 255.0F))};
    CHECK(near(sample.alpha, alpha));
    check_color(sample, letter::Rgb{170U, 170U, 170U});
    CHECK(near(sample.luminance, channel / 255.0F));
}

TEST_CASE(resample_rejects_bad_sizes) {
    const letter::Image image{make_image(1U, 1U, {letter::Rgba{10U, 20U, 30U, 255U}})};
    letter::SampleGrid grid{};
    CHECK(letter::resample(image, 0U, 1U, grid) == takt::Status::kInvalidArgument);
    CHECK(grid.empty());
    CHECK(letter::resample(image, 1U, 0U, grid) == takt::Status::kInvalidArgument);
    CHECK(grid.empty());
    CHECK(letter::resample(image, letter::kMaxGridSide + 1U, 1U, grid) == takt::Status::kResourceLimit);
    CHECK(grid.empty());
    CHECK(letter::resample(image, 1U, letter::kMaxGridSide + 1U, grid) == takt::Status::kResourceLimit);
    CHECK(grid.empty());
}

TEST_CASE(resample_rounds_ties_away_from_zero) {
    std::uint32_t rows{0U};
    CHECK(letter::fit_rows(100U, 100U, 5U, 0.5F, rows) == takt::Status::kOk);
    CHECK(rows == 3U);
    const letter::Image image{make_image(2U, 1U, {letter::Rgba{0U, 0U, 0U, 255U},
                                                     letter::Rgba{1U, 1U, 1U, 255U}})};
    letter::SampleGrid grid{};
    REQUIRE(letter::resample(image, 1U, 1U, grid) == takt::Status::kOk);
    REQUIRE(!grid.empty());
    check_color(grid.at(0U, 0U), letter::Rgb{1U, 1U, 1U});
    CHECK(near(grid.at(0U, 0U).alpha, 1.0F));
}

TEST_CASE(resample_last_bound_stays_inside) {
    const letter::Image image{make_image(3U, 1U, {letter::Rgba{10U, 10U, 10U, 255U},
                                                     letter::Rgba{20U, 20U, 20U, 255U},
                                                     letter::Rgba{30U, 30U, 30U, 255U}})};
    letter::SampleGrid grid{};
    REQUIRE(letter::resample(image, 187U, 1U, grid) == takt::Status::kOk);
    REQUIRE(grid.width() == 187U);
    check_color(grid.at(0U, 0U), letter::Rgb{10U, 10U, 10U});
    check_color(grid.at(186U, 0U), letter::Rgb{30U, 30U, 30U});
}
