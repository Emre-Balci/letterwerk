// Tests of letter/process/adjust.hpp.
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

#include "letter/process/adjust.hpp"
#include "takt/core/status.hpp"
#include "takt/numeric/float.hpp"
#include "takt/numeric/integer.hpp"
#include "test_framework.hpp"

namespace {

constexpr float kLuminanceTolerance{1e-4F};

letter::SampleGrid make_grid(const std::uint32_t width, const std::uint32_t height,
                               const std::vector<float>& luminances,
                               const std::vector<float>& alphas) noexcept {
    letter::SampleGrid grid{};
    if (grid.reset(width, height) != takt::Status::kOk) {
        return grid;
    }
    for (std::size_t index{0U}; index < luminances.size(); ++index) {
        const std::size_t x{index % static_cast<std::size_t>(width)};
        const std::size_t y{index / static_cast<std::size_t>(width)};
        letter::Sample& sample{
            grid.at(static_cast<std::uint32_t>(x), static_cast<std::uint32_t>(y))};
        sample.luminance = luminances[index];
        sample.alpha = alphas[index];
    }
    return grid;
}

letter::SampleGrid make_row(const std::vector<float>& luminances, const float alpha) noexcept {
    const std::vector<float> alphas(luminances.size(), alpha);
    return make_grid(takt::saturating_narrow<std::uint32_t>(luminances.size()), 1U, luminances, alphas);
}

[[nodiscard]] bool luminance_is(const letter::SampleGrid& grid, const std::uint32_t x,
                                const std::uint32_t y, const float expected) noexcept {
    return takt::approx_equal(grid.at(x, y).luminance, expected, kLuminanceTolerance, 0.0F);
}

}  // namespace

TEST_CASE(adjust_rejects_out_of_range_values) {
    letter::SampleGrid grid{};
    REQUIRE(grid.reset(2U, 2U) == takt::Status::kOk);
    letter::Adjustments contrast{};
    contrast.contrast = -0.5F;
    CHECK(letter::adjust(grid, contrast) == takt::Status::kInvalidArgument);
    letter::Adjustments brightness{};
    brightness.brightness = 1.5F;
    CHECK(letter::adjust(grid, brightness) == takt::Status::kInvalidArgument);
    letter::Adjustments gamma{};
    gamma.gamma = 0.0F;
    CHECK(letter::adjust(grid, gamma) == takt::Status::kInvalidArgument);
    letter::Adjustments not_a_number{};
    not_a_number.contrast = std::numeric_limits<float>::quiet_NaN();
    CHECK(letter::adjust(grid, not_a_number) == takt::Status::kInvalidArgument);
}

TEST_CASE(adjust_defaults_change_nothing) {
    letter::SampleGrid grid{make_row(std::vector<float>{0.1F, 0.5F, 0.9F}, 1.0F)};
    CHECK(letter::adjust(grid, letter::Adjustments{}) == takt::Status::kOk);
    CHECK(luminance_is(grid, 0U, 0U, 0.1F));
    CHECK(luminance_is(grid, 1U, 0U, 0.5F));
    CHECK(luminance_is(grid, 2U, 0U, 0.9F));
}

TEST_CASE(adjust_contrast) {
    letter::SampleGrid grid{make_row(std::vector<float>{0.25F, 0.6F}, 1.0F)};
    letter::Adjustments adjustments{};
    adjustments.contrast = 2.0F;
    CHECK(letter::adjust(grid, adjustments) == takt::Status::kOk);
    CHECK(luminance_is(grid, 0U, 0U, 0.0F));
    CHECK(luminance_is(grid, 1U, 0U, 0.7F));
}

TEST_CASE(adjust_brightness_clamps) {
    letter::SampleGrid bright{make_row(std::vector<float>{0.9F}, 1.0F)};
    letter::Adjustments add{};
    add.brightness = 0.2F;
    CHECK(letter::adjust(bright, add) == takt::Status::kOk);
    CHECK(luminance_is(bright, 0U, 0U, 1.0F));
    letter::SampleGrid dark{make_row(std::vector<float>{0.3F}, 1.0F)};
    letter::Adjustments subtract{};
    subtract.brightness = -0.5F;
    CHECK(letter::adjust(dark, subtract) == takt::Status::kOk);
    CHECK(luminance_is(dark, 0U, 0U, 0.0F));
}

TEST_CASE(adjust_gamma) {
    letter::SampleGrid grid{make_row(std::vector<float>{0.25F, 0.0F, 1.0F}, 1.0F)};
    letter::Adjustments adjustments{};
    adjustments.gamma = 2.0F;
    CHECK(letter::adjust(grid, adjustments) == takt::Status::kOk);
    CHECK(luminance_is(grid, 0U, 0U, 0.5F));
    CHECK(luminance_is(grid, 1U, 0U, 0.0F));
    CHECK(luminance_is(grid, 2U, 0U, 1.0F));
}

TEST_CASE(adjust_invert_comes_last) {
    letter::SampleGrid gamma_and_invert{make_row(std::vector<float>{0.25F}, 1.0F)};
    letter::Adjustments adjustments{};
    adjustments.gamma = 2.0F;
    adjustments.invert = true;
    CHECK(letter::adjust(gamma_and_invert, adjustments) == takt::Status::kOk);
    CHECK(luminance_is(gamma_and_invert, 0U, 0U, 0.5F));
    letter::SampleGrid invert_only{make_row(std::vector<float>{0.2F}, 1.0F)};
    letter::Adjustments inverted{};
    inverted.invert = true;
    CHECK(letter::adjust(invert_only, inverted) == takt::Status::kOk);
    CHECK(luminance_is(invert_only, 0U, 0U, 0.8F));
}

TEST_CASE(adjust_stretch_ignores_outliers) {
    constexpr std::size_t kCount{251U};
    std::vector<float> luminances(kCount, 0.0F);
    for (std::size_t index{0U}; index < kCount; ++index) {
        luminances[index] = static_cast<float>(0.4 + ((0.2 * static_cast<double>(index)) / 250.0));
    }
    luminances[0U] = 0.0F;
    luminances[kCount - 1U] = 1.0F;
    const std::vector<float> alphas(kCount, 1.0F);
    letter::SampleGrid grid{make_grid(static_cast<std::uint32_t>(kCount), 1U, luminances, alphas)};
    letter::Adjustments adjustments{};
    adjustments.levels = letter::Levels::kStretch;
    CHECK(letter::adjust(grid, adjustments) == takt::Status::kOk);
    CHECK(luminance_is(grid, 0U, 0U, 0.0F));
    CHECK(luminance_is(grid, 62U, 0U, 0.24390F));
    CHECK(luminance_is(grid, 250U, 0U, 1.0F));
}

TEST_CASE(adjust_stretch_counts_visible_samples_only) {
    constexpr std::size_t kCount{53U};
    constexpr std::size_t kVisibleCount{51U};
    std::vector<float> luminances(kCount, 0.0F);
    for (std::size_t index{0U}; index < kVisibleCount; ++index) {
        luminances[index] = static_cast<float>(0.25 + ((0.5 * static_cast<double>(index)) / 50.0));
    }
    luminances[51U] = 0.0F;
    luminances[52U] = 1.0F;
    std::vector<float> alphas(kCount, 1.0F);
    alphas[51U] = 0.0F;
    alphas[52U] = 0.0F;
    letter::SampleGrid grid{make_grid(static_cast<std::uint32_t>(kCount), 1U, luminances, alphas)};
    letter::Adjustments adjustments{};
    adjustments.levels = letter::Levels::kStretch;
    CHECK(letter::adjust(grid, adjustments) == takt::Status::kOk);
    CHECK(luminance_is(grid, 5U, 0U, 0.1F));
    CHECK(luminance_is(grid, 25U, 0U, 0.5F));
}

TEST_CASE(adjust_stretch_leaves_a_flat_grid) {
    const std::vector<float> luminances(4U, 0.5F);
    letter::SampleGrid grid{make_row(luminances, 1.0F)};
    letter::Adjustments adjustments{};
    adjustments.levels = letter::Levels::kStretch;
    CHECK(letter::adjust(grid, adjustments) == takt::Status::kOk);
    for (std::uint32_t x{0U}; x < grid.width(); ++x) {
        CHECK(luminance_is(grid, x, 0U, 0.5F));
    }
}

TEST_CASE(adjust_equalize) {
    letter::SampleGrid grid{make_row(std::vector<float>{0.0F, 0.25F, 0.5F, 1.0F}, 1.0F)};
    letter::Adjustments adjustments{};
    adjustments.levels = letter::Levels::kEqualize;
    CHECK(letter::adjust(grid, adjustments) == takt::Status::kOk);
    CHECK(luminance_is(grid, 0U, 0U, 0.0F));
    CHECK(luminance_is(grid, 1U, 0U, 1.0F / 3.0F));
    CHECK(luminance_is(grid, 2U, 0U, 2.0F / 3.0F));
    CHECK(luminance_is(grid, 3U, 0U, 1.0F));
}

TEST_CASE(adjust_levels_without_visible_samples) {
    const std::vector<float> luminances{0.2F, 0.5F, 0.8F};
    const std::vector<float> alphas(3U, 0.0F);
    letter::SampleGrid stretched{make_grid(3U, 1U, luminances, alphas)};
    letter::Adjustments stretch{};
    stretch.levels = letter::Levels::kStretch;
    CHECK(letter::adjust(stretched, stretch) == takt::Status::kOk);
    CHECK(luminance_is(stretched, 0U, 0U, 0.2F));
    CHECK(luminance_is(stretched, 1U, 0U, 0.5F));
    CHECK(luminance_is(stretched, 2U, 0U, 0.8F));
    letter::SampleGrid equalized{make_grid(3U, 1U, luminances, alphas)};
    letter::Adjustments equalize{};
    equalize.levels = letter::Levels::kEqualize;
    CHECK(letter::adjust(equalized, equalize) == takt::Status::kOk);
    CHECK(luminance_is(equalized, 0U, 0U, 0.2F));
    CHECK(luminance_is(equalized, 1U, 0U, 0.5F));
    CHECK(luminance_is(equalized, 2U, 0U, 0.8F));
}

TEST_CASE(adjust_keeps_alpha_and_colour) {
    letter::SampleGrid grid{make_grid(3U, 1U, std::vector<float>{0.2F, 0.5F, 0.8F},
                                        std::vector<float>{1.0F, 0.5F, 0.0F})};
    grid.at(0U, 0U).color = letter::Rgb{10U, 20U, 30U};
    grid.at(1U, 0U).color = letter::Rgb{40U, 50U, 60U};
    grid.at(2U, 0U).color = letter::Rgb{70U, 80U, 90U};
    const float alpha0{grid.at(0U, 0U).alpha};
    const float alpha1{grid.at(1U, 0U).alpha};
    const float alpha2{grid.at(2U, 0U).alpha};
    const letter::Rgb colour0{grid.at(0U, 0U).color};
    const letter::Rgb colour1{grid.at(1U, 0U).color};
    const letter::Rgb colour2{grid.at(2U, 0U).color};
    letter::Adjustments adjustments{};
    adjustments.contrast = 3.0F;
    adjustments.invert = true;
    CHECK(letter::adjust(grid, adjustments) == takt::Status::kOk);
    CHECK(takt::approx_equal(grid.at(0U, 0U).alpha, alpha0, 1e-6F, 0.0F));
    CHECK(takt::approx_equal(grid.at(1U, 0U).alpha, alpha1, 1e-6F, 0.0F));
    CHECK(takt::approx_equal(grid.at(2U, 0U).alpha, alpha2, 1e-6F, 0.0F));
    CHECK(grid.at(0U, 0U).color == colour0);
    CHECK(grid.at(1U, 0U).color == colour1);
    CHECK(grid.at(2U, 0U).color == colour2);
}

TEST_CASE(adjust_rejects_bad_levels) {
    letter::SampleGrid grid{make_row(std::vector<float>{0.25F, 0.75F}, 1.0F)};
    letter::Adjustments adjustments{};
    adjustments.levels = static_cast<letter::Levels>(7U);
    CHECK(letter::adjust(grid, adjustments) == takt::Status::kInvalidArgument);
    CHECK(luminance_is(grid, 0U, 0U, 0.25F));
    CHECK(luminance_is(grid, 1U, 0U, 0.75F));
}

TEST_CASE(adjust_rejects_an_empty_grid) {
    letter::SampleGrid grid{};
    CHECK(letter::adjust(grid, letter::Adjustments{}) == takt::Status::kInvalidArgument);
    CHECK(grid.empty());
}

TEST_CASE(adjust_sanitises_luminance) {
    letter::SampleGrid grid{make_row(
        std::vector<float>{std::numeric_limits<float>::quiet_NaN(), 1.5F}, 1.0F)};
    CHECK(letter::adjust(grid, letter::Adjustments{}) == takt::Status::kOk);
    CHECK(luminance_is(grid, 0U, 0U, 0.0F));
    CHECK(luminance_is(grid, 1U, 0U, 1.0F));
}

TEST_CASE(adjust_equalize_below_the_lowest_bin_is_black) {
    letter::SampleGrid grid{make_grid(3U, 1U, std::vector<float>{0.0F, 0.5F, 1.0F},
                                        std::vector<float>{0.0F, 1.0F, 1.0F})};
    letter::Adjustments adjustments{};
    adjustments.levels = letter::Levels::kEqualize;
    CHECK(letter::adjust(grid, adjustments) == takt::Status::kOk);
    CHECK(luminance_is(grid, 0U, 0U, 0.0F));
    CHECK(luminance_is(grid, 1U, 0U, 0.0F));
    CHECK(luminance_is(grid, 2U, 0U, 1.0F));
}
