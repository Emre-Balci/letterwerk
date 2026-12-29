#include "letter/limits.hpp"
#include "letter/process/sample_grid.hpp"
#include "takt/core/status.hpp"
#include "takt/numeric/float.hpp"
#include "test_framework.hpp"

TEST_CASE(sample_grid_reset_holds_default_samples) {
    letter::SampleGrid grid{};
    CHECK(grid.empty());
    REQUIRE(grid.reset(3U, 2U) == takt::Status::kOk);
    CHECK(grid.width() == 3U);
    CHECK(grid.height() == 2U);
    CHECK(!grid.empty());
    const letter::Sample& sample{grid.at(2U, 1U)};
    CHECK(takt::approx_equal(sample.luminance, 0.0F, 1e-9F, 0.0F));
    CHECK(takt::approx_equal(sample.alpha, 0.0F, 1e-9F, 0.0F));
    CHECK((sample.color == letter::Rgb{0U, 0U, 0U}));
}

TEST_CASE(sample_grid_at_writes_one_sample) {
    letter::SampleGrid grid{};
    REQUIRE(grid.reset(2U, 2U) == takt::Status::kOk);
    grid.at(1U, 0U).luminance = 0.75F;
    grid.at(1U, 0U).color = letter::Rgb{1U, 2U, 3U};
    CHECK(takt::approx_equal(grid.at(1U, 0U).luminance, 0.75F, 1e-9F, 0.0F));
    CHECK((grid.at(1U, 0U).color == letter::Rgb{1U, 2U, 3U}));
    CHECK(takt::approx_equal(grid.at(0U, 1U).luminance, 0.0F, 1e-9F, 0.0F));
    // A reset clears every sample.
    REQUIRE(grid.reset(2U, 2U) == takt::Status::kOk);
    CHECK(takt::approx_equal(grid.at(1U, 0U).luminance, 0.0F, 1e-9F, 0.0F));
}

TEST_CASE(sample_grid_reset_checks_its_limits) {
    letter::SampleGrid grid{};
    REQUIRE(grid.reset(2U, 2U) == takt::Status::kOk);
    CHECK(grid.reset(0U, 1U) == takt::Status::kInvalidArgument);
    CHECK(grid.empty());
    CHECK(grid.reset(1U, 0U) == takt::Status::kInvalidArgument);
    CHECK(grid.reset(letter::kMaxGridSide + 1U, 1U) == takt::Status::kResourceLimit);
    CHECK(grid.empty());
    CHECK(grid.reset(1U, letter::kMaxGridSide + 1U) == takt::Status::kResourceLimit);
    CHECK(grid.reset(letter::kMaxGridSide, 1U) == takt::Status::kOk);
    grid.clear();
    CHECK(grid.empty());
    CHECK(grid.width() == 0U);
}
