// Tests of letter/app/animation.hpp: pictures loaded as frames.
#include <cstdint>
#include <string>
#include <vector>

#include "letter/app/animation.hpp"
#include "letter/codec/gif.hpp"
#include "letter/codec/pnm.hpp"
#include "letter/image/color.hpp"
#include "letter/image/image.hpp"
#include "takt/core/status.hpp"
#include "takt/file/whole_file.hpp"
#include "temp_directory.hpp"
#include "test_framework.hpp"

namespace {

static_assert(letter::playback_delay_ms(0U) == letter::kDefaultFrameDelayMs, "no delay: the default");
static_assert(letter::playback_delay_ms(9U) == letter::kDefaultFrameDelayMs, "below 10 ms: the default");
static_assert(letter::playback_delay_ms(10U) == 10U, "10 ms is kept");
static_assert(letter::playback_delay_ms(250U) == 250U, "a longer delay is kept");

letter::Image two_by_two() noexcept {
    letter::Image image{};
    if (!takt::is_ok(image.reset(2U, 2U, letter::Rgba{255U, 0U, 0U, 255U}))) {
        return letter::Image{};
    }
    image.set_pixel(1U, 1U, letter::Rgba{0U, 0U, 255U, 255U});
    return image;
}

}  // namespace

TEST_CASE(animation_a_still_picture_is_one_frame) {
    const letter::Image image{two_by_two()};
    REQUIRE(!image.empty());
    std::vector<std::uint8_t> ppm{};
    letter::encode_ppm(image, ppm);

    std::vector<letter::AnimationFrame> frames{};
    REQUIRE(letter::decode_animation(ppm, frames) == takt::Status::kOk);
    REQUIRE(frames.size() == 1U);
    CHECK(frames[0].image == image);
    CHECK(frames[0].delay_ms == 0U);
}

TEST_CASE(animation_errors) {
    std::vector<letter::AnimationFrame> frames{};
    frames.push_back(letter::AnimationFrame{two_by_two(), 5U});
    const std::vector<std::uint8_t> empty{};
    CHECK(letter::decode_animation(empty, frames) == takt::Status::kNotSupported);
    CHECK(frames.empty());

    frames.push_back(letter::AnimationFrame{two_by_two(), 5U});
    CHECK(letter::load_animation(nullptr, frames) == takt::Status::kInvalidArgument);
    CHECK(frames.empty());
}

TEST_CASE(animation_load_reads_a_file) {
    const test::TempDirectory directory{};
    REQUIRE(directory.valid());
    const letter::Image image{two_by_two()};
    std::vector<std::uint8_t> ppm{};
    letter::encode_ppm(image, ppm);
    const std::string path{directory.entry("picture.ppm")};
    REQUIRE(takt::write_file(path.c_str(), ppm, 0x1A4U) == takt::Status::kOk);

    std::vector<letter::AnimationFrame> frames{};
    REQUIRE(letter::load_animation(path.c_str(), frames) == takt::Status::kOk);
    REQUIRE(frames.size() == 1U);
    CHECK(frames[0].image == image);

    const std::string missing{directory.entry("missing.gif")};
    CHECK(letter::load_animation(missing.c_str(), frames) == takt::Status::kNotFound);
    CHECK(frames.empty());
}
