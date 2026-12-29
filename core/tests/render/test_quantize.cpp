#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

#include "letter/render/quantize.hpp"
#include "takt/core/status.hpp"
#include "test_framework.hpp"

namespace {

constexpr std::array<letter::Dither, 5U> kDithers{
    letter::Dither::kNone, letter::Dither::kFloydSteinberg, letter::Dither::kAtkinson,
    letter::Dither::kBayer4, letter::Dither::kBayer8};

constexpr std::array<std::uint32_t, 2U> kLevelCounts{2U, 10U};

[[nodiscard]] letter::SampleGrid uniform_grid(const std::uint32_t width, const std::uint32_t height,
                                                const float luminance) noexcept {
    letter::SampleGrid grid{};
    static_cast<void>(grid.reset(width, height));
    for (std::uint32_t y{0U}; y < height; ++y) {
        for (std::uint32_t x{0U}; x < width; ++x) {
            grid.at(x, y).luminance = luminance;
        }
    }
    return grid;
}

[[nodiscard]] std::size_t count_of(const std::vector<std::uint8_t>& levels, const std::uint8_t value) noexcept {
    std::size_t count{0U};
    for (const std::uint8_t level : levels) {
        if (level == value) {
            ++count;
        }
    }
    return count;
}

}  // namespace

TEST_CASE(quantize_rejects_fewer_than_two_levels) {
    letter::SampleGrid grid{};
    REQUIRE(grid.reset(2U, 2U) == takt::Status::kOk);
    std::vector<std::uint8_t> levels(3U, 1U);
    CHECK(letter::quantize(grid, 1U, letter::Dither::kNone, levels) == takt::Status::kInvalidArgument);
    CHECK(levels.empty());
    CHECK(letter::quantize(grid, 257U, letter::Dither::kNone, levels) == takt::Status::kInvalidArgument);
    const letter::SampleGrid empty{};
    CHECK(letter::quantize(empty, 2U, letter::Dither::kNone, levels) == takt::Status::kInvalidArgument);
}

TEST_CASE(quantize_none_picks_the_nearest_level) {
    letter::SampleGrid grid{};
    REQUIRE(grid.reset(5U, 1U) == takt::Status::kOk);
    grid.at(0U, 0U).luminance = 0.0F;
    grid.at(1U, 0U).luminance = 1.0F;
    grid.at(2U, 0U).luminance = 0.5F;
    grid.at(3U, 0U).luminance = 0.04F;
    grid.at(4U, 0U).luminance = 0.06F;
    std::vector<std::uint8_t> levels{};
    REQUIRE(letter::quantize(grid, 10U, letter::Dither::kNone, levels) == takt::Status::kOk);
    REQUIRE(levels.size() == 5U);
    CHECK(levels[0U] == 0U);
    CHECK(levels[1U] == 9U);
    CHECK(levels[2U] == 5U);
    CHECK(levels[3U] == 0U);
    CHECK(levels[4U] == 1U);
}

TEST_CASE(quantize_none_two_levels) {
    letter::SampleGrid grid{};
    REQUIRE(grid.reset(2U, 1U) == takt::Status::kOk);
    grid.at(0U, 0U).luminance = 0.49F;
    grid.at(1U, 0U).luminance = 0.51F;
    std::vector<std::uint8_t> levels{};
    REQUIRE(letter::quantize(grid, 2U, letter::Dither::kNone, levels) == takt::Status::kOk);
    REQUIRE(levels.size() == 2U);
    CHECK(levels[0U] == 0U);
    CHECK(levels[1U] == 1U);
}

TEST_CASE(quantize_keeps_exact_levels_in_every_mode) {
    for (const letter::Dither dither : kDithers) {
        for (const std::uint32_t level_count : kLevelCounts) {
            const letter::SampleGrid zero{uniform_grid(8U, 8U, 0.0F)};
            std::vector<std::uint8_t> levels{};
            REQUIRE(letter::quantize(zero, level_count, dither, levels) == takt::Status::kOk);
            CHECK(levels.size() == 64U);
            CHECK(count_of(levels, 0U) == 64U);
            const letter::SampleGrid one{uniform_grid(8U, 8U, 1.0F)};
            REQUIRE(letter::quantize(one, level_count, dither, levels) == takt::Status::kOk);
            CHECK(levels.size() == 64U);
            CHECK(count_of(levels, static_cast<std::uint8_t>(level_count - 1U)) == 64U);
        }
        const letter::SampleGrid five_ninths{uniform_grid(8U, 8U, 5.0F / 9.0F)};
        std::vector<std::uint8_t> levels{};
        REQUIRE(letter::quantize(five_ninths, 10U, dither, levels) == takt::Status::kOk);
        CHECK(levels.size() == 64U);
        CHECK(count_of(levels, 5U) == 64U);
    }
}

TEST_CASE(quantize_floyd_steinberg_row) {
    const letter::SampleGrid grid{uniform_grid(4U, 1U, 0.5F)};
    std::vector<std::uint8_t> levels{};
    REQUIRE(letter::quantize(grid, 2U, letter::Dither::kFloydSteinberg, levels) == takt::Status::kOk);
    REQUIRE(levels.size() == 4U);
    CHECK(levels[0U] == 1U);
    CHECK(levels[1U] == 0U);
    CHECK(levels[2U] == 1U);
    CHECK(levels[3U] == 0U);
}

TEST_CASE(quantize_atkinson_row) {
    const letter::SampleGrid grid{uniform_grid(4U, 1U, 0.5F)};
    std::vector<std::uint8_t> levels{};
    REQUIRE(letter::quantize(grid, 2U, letter::Dither::kAtkinson, levels) == takt::Status::kOk);
    REQUIRE(levels.size() == 4U);
    CHECK(levels[0U] == 1U);
    CHECK(levels[1U] == 0U);
    CHECK(levels[2U] == 0U);
    CHECK(levels[3U] == 1U);
}

TEST_CASE(quantize_floyd_steinberg_keeps_the_mean) {
    const letter::SampleGrid grid{uniform_grid(16U, 16U, 0.25F)};
    std::vector<std::uint8_t> levels{};
    REQUIRE(letter::quantize(grid, 2U, letter::Dither::kFloydSteinberg, levels) == takt::Status::kOk);
    REQUIRE(levels.size() == 256U);
    const std::size_t ones{count_of(levels, 1U)};
    CHECK(ones >= 52U);
    CHECK(ones <= 76U);
}

TEST_CASE(quantize_bayer4_checkerboard) {
    constexpr std::array<std::uint8_t, 16U> kCheckerboard{0U, 1U, 0U, 1U, 1U, 0U, 1U, 0U,
                                                          0U, 1U, 0U, 1U, 1U, 0U, 1U, 0U};
    const letter::SampleGrid grid{uniform_grid(4U, 4U, 0.5F)};
    std::vector<std::uint8_t> levels{};
    REQUIRE(letter::quantize(grid, 2U, letter::Dither::kBayer4, levels) == takt::Status::kOk);
    REQUIRE(levels.size() == kCheckerboard.size());
    for (std::size_t index{0U}; index < kCheckerboard.size(); ++index) {
        CHECK(levels[index] == kCheckerboard[index]);
    }
}

TEST_CASE(quantize_bayer4_quarter) {
    const letter::SampleGrid grid{uniform_grid(4U, 4U, 0.25F)};
    std::vector<std::uint8_t> levels{};
    REQUIRE(letter::quantize(grid, 2U, letter::Dither::kBayer4, levels) == takt::Status::kOk);
    REQUIRE(levels.size() == 16U);
    CHECK(count_of(levels, 1U) == 4U);
    CHECK(levels[4U] == 1U);
    CHECK(levels[6U] == 1U);
    CHECK(levels[12U] == 1U);
    CHECK(levels[14U] == 1U);
}

TEST_CASE(quantize_bayer8_first_row) {
    constexpr std::array<std::uint8_t, 8U> kFirstRow{0U, 1U, 0U, 1U, 0U, 1U, 0U, 1U};
    const letter::SampleGrid grid{uniform_grid(8U, 8U, 0.5F)};
    std::vector<std::uint8_t> levels{};
    REQUIRE(letter::quantize(grid, 2U, letter::Dither::kBayer8, levels) == takt::Status::kOk);
    REQUIRE(levels.size() == 64U);
    for (std::size_t index{0U}; index < kFirstRow.size(); ++index) {
        CHECK(levels[index] == kFirstRow[index]);
    }
    CHECK(count_of(levels, 1U) == 32U);
}

TEST_CASE(quantize_output_size_and_errors) {
    const letter::SampleGrid grid{uniform_grid(3U, 2U, 0.5F)};
    std::vector<std::uint8_t> levels{};
    REQUIRE(letter::quantize(grid, 2U, letter::Dither::kNone, levels) == takt::Status::kOk);
    CHECK(levels.size() == 6U);
    CHECK(letter::quantize(grid, 1U, letter::Dither::kNone, levels) == takt::Status::kInvalidArgument);
    CHECK(levels.empty());
    CHECK(letter::quantize(grid, 257U, letter::Dither::kNone, levels) == takt::Status::kInvalidArgument);
    CHECK(levels.empty());
    const letter::SampleGrid empty{};
    CHECK(letter::quantize(empty, 2U, letter::Dither::kNone, levels) == takt::Status::kInvalidArgument);
    CHECK(levels.empty());
    const letter::Dither bad_dither{static_cast<letter::Dither>(9U)};
    CHECK(letter::quantize(grid, 2U, bad_dither, levels) == takt::Status::kInvalidArgument);
    CHECK(levels.empty());
}

TEST_CASE(quantize_nan_counts_as_zero) {
    letter::SampleGrid grid{};
    REQUIRE(grid.reset(2U, 1U) == takt::Status::kOk);
    grid.at(0U, 0U).luminance = std::numeric_limits<float>::quiet_NaN();
    grid.at(1U, 0U).luminance = 1.0F;
    std::vector<std::uint8_t> levels{};
    REQUIRE(letter::quantize(grid, 10U, letter::Dither::kNone, levels) == takt::Status::kOk);
    REQUIRE(levels.size() == 2U);
    CHECK(levels[0U] == 0U);
    CHECK(levels[1U] == 9U);
    REQUIRE(letter::quantize(grid, 10U, letter::Dither::kFloydSteinberg, levels) == takt::Status::kOk);
    REQUIRE(levels.size() == 2U);
    CHECK(levels[0U] == 0U);
    CHECK(levels[1U] == 9U);
}
