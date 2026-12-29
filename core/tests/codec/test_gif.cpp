// Tests of letter/codec/gif.hpp: the walk through a GIF's blocks, and every frame decoded.
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "letter/codec/gif.hpp"
#include "letter/image/color.hpp"
#include "takt/core/status.hpp"
#include "test_framework.hpp"

namespace {

/// A 2 × 2 GIF89a with a global colour table and three frames; its delays are 10, 20 and 0 hundredths.
[[nodiscard]] std::vector<std::uint8_t> animation_gif() {
    return {
        // Header and logical screen.
        0x47U, 0x49U, 0x46U, 0x38U, 0x39U, 0x61U, 0x02U, 0x00U, 0x02U, 0x00U, 0x81U, 0x00U, 0x00U,
        // Global colour table: red, green, blue, white.
        0xFFU, 0x00U, 0x00U, 0x00U, 0xFFU, 0x00U, 0x00U, 0x00U, 0xFFU, 0xFFU, 0xFFU, 0xFFU,
        // Graphic control extension: delay 10 hundredths.
        0x21U, 0xF9U, 0x04U, 0x04U, 0x0AU, 0x00U, 0x00U, 0x00U,
        // Image 1: the whole picture, indices 0 1 2 3.
        0x2CU, 0x00U, 0x00U, 0x00U, 0x00U, 0x02U, 0x00U, 0x02U, 0x00U, 0x00U,
        0x02U, 0x03U, 0x44U, 0x34U, 0x05U, 0x00U,
        // Graphic control extension: delay 20 hundredths.
        0x21U, 0xF9U, 0x04U, 0x04U, 0x14U, 0x00U, 0x00U, 0x00U,
        // Image 2: the whole picture, indices 3 2 1 0.
        0x2CU, 0x00U, 0x00U, 0x00U, 0x00U, 0x02U, 0x00U, 0x02U, 0x00U, 0x00U,
        0x02U, 0x03U, 0x9CU, 0x02U, 0x05U, 0x00U,
        // Graphic control extension: delay 0, transparent index 3.
        0x21U, 0xF9U, 0x04U, 0x05U, 0x00U, 0x00U, 0x03U, 0x00U,
        // Image 3: the pixel (1, 1), index 1.
        0x2CU, 0x01U, 0x00U, 0x01U, 0x00U, 0x01U, 0x00U, 0x01U, 0x00U, 0x00U,
        0x02U, 0x02U, 0x4CU, 0x01U, 0x00U,
        // Trailer.
        0x3BU};
}

/// A GIF header and logical screen descriptor without a colour table.
[[nodiscard]] std::vector<std::uint8_t> make_header(const std::uint16_t width, const std::uint16_t height,
                                                    const std::uint8_t packed) {
    return {0x47U,
            0x49U,
            0x46U,
            0x38U,
            0x39U,
            0x61U,
            static_cast<std::uint8_t>(width & 0x00FFU),
            static_cast<std::uint8_t>(width >> 8U),
            static_cast<std::uint8_t>(height & 0x00FFU),
            static_cast<std::uint8_t>(height >> 8U),
            packed,
            0x00U,
            0x00U};
}

[[nodiscard]] std::vector<std::uint8_t> first_bytes(const std::vector<std::uint8_t>& data,
                                                    const std::size_t count) {
    std::vector<std::uint8_t> result{data};
    result.resize(count);
    return result;
}

/// A 1 × 1 image descriptor (2C, the four 16-bit numbers, packed 0), its code size and an empty sub-block.
constexpr std::array<std::uint8_t, 12U> kImageBlock{
    0x2CU, 0x00U, 0x00U, 0x00U, 0x00U, 0x01U, 0x00U, 0x01U, 0x00U, 0x00U, 0x02U, 0x00U};

/// A header, @p count image blocks and a trailer.
[[nodiscard]] std::vector<std::uint8_t> make_image_sequence(const std::uint32_t count, const std::uint16_t width,
                                                            const std::uint16_t height) {
    std::vector<std::uint8_t> data{make_header(width, height, 0x00U)};
    for (std::uint32_t index{0U}; index < count; ++index) {
        data.insert(data.end(), kImageBlock.begin(), kImageBlock.end());
    }
    data.push_back(0x3BU);
    return data;
}

}  // namespace

TEST_CASE(gif_contract_short_and_empty_input) {
    // 12 bytes: one fewer than a header and a logical screen descriptor.
    const std::vector<std::uint8_t> short_gif{0x47U, 0x49U, 0x46U, 0x38U, 0x39U, 0x61U,
                                              0x01U, 0x00U, 0x01U, 0x00U, 0x00U, 0x00U};
    letter::GifLayout layout{7U, 7U, 7U};
    CHECK(letter::count_gif_frames(short_gif, layout) == takt::Status::kInvalidArgument);
    CHECK(layout.width == 0U);
    CHECK(layout.height == 0U);
    CHECK(layout.frames == 0U);

    const std::vector<std::uint8_t> empty{};
    std::vector<letter::AnimationFrame> frames(1U);
    CHECK(letter::decode_gif_animation(empty, frames) == takt::Status::kInvalidArgument);
    CHECK(frames.empty());
}

TEST_CASE(gif_count_the_animation) {
    const std::vector<std::uint8_t> animation{animation_gif()};
    letter::GifLayout layout{};
    CHECK(letter::count_gif_frames(animation, layout) == takt::Status::kOk);
    CHECK(layout.width == 2U);
    CHECK(layout.height == 2U);
    CHECK(layout.frames == 3U);
}

TEST_CASE(gif_count_without_trailer) {
    const std::vector<std::uint8_t> animation{animation_gif()};
    const std::vector<std::uint8_t> without_trailer{first_bytes(animation, 96U)};

    letter::GifLayout layout{};
    CHECK(letter::count_gif_frames(without_trailer, layout) == takt::Status::kOk);
    CHECK(layout.width == 2U);
    CHECK(layout.height == 2U);
    CHECK(layout.frames == 3U);

    const std::vector<std::uint8_t> after_image_two{first_bytes(animation, 73U)};
    layout = letter::GifLayout{};
    CHECK(letter::count_gif_frames(after_image_two, layout) == takt::Status::kOk);
    CHECK(layout.width == 2U);
    CHECK(layout.height == 2U);
    CHECK(layout.frames == 2U);

    std::vector<std::uint8_t> followed{animation};
    followed.insert(followed.end(), 5U, 0x55U);
    layout = letter::GifLayout{};
    CHECK(letter::count_gif_frames(followed, layout) == takt::Status::kOk);
    CHECK(layout.width == 2U);
    CHECK(layout.height == 2U);
    CHECK(layout.frames == 3U);
}

TEST_CASE(gif_count_truncated_inside_a_block) {
    const std::vector<std::uint8_t> animation{animation_gif()};
    const std::vector<std::uint8_t> inside_descriptor{first_bytes(animation, 60U)};
    letter::GifLayout layout{7U, 7U, 7U};
    CHECK(letter::count_gif_frames(inside_descriptor, layout) == takt::Status::kInvalidArgument);
    CHECK(layout.width == 0U);
    CHECK(layout.height == 0U);
    CHECK(layout.frames == 0U);

    const std::vector<std::uint8_t> inside_sub_block{first_bytes(animation, 47U)};
    layout = letter::GifLayout{7U, 7U, 7U};
    CHECK(letter::count_gif_frames(inside_sub_block, layout) == takt::Status::kInvalidArgument);
    CHECK(layout.width == 0U);
    CHECK(layout.height == 0U);
    CHECK(layout.frames == 0U);
}

TEST_CASE(gif_count_rejects_bad_input) {
    std::vector<std::uint8_t> unknown_block{animation_gif()};
    unknown_block[49U] = 0x00U;
    letter::GifLayout layout{7U, 7U, 7U};
    CHECK(letter::count_gif_frames(unknown_block, layout) == takt::Status::kInvalidArgument);
    CHECK(layout.frames == 0U);

    std::vector<std::uint8_t> bad_signature{animation_gif()};
    bad_signature[4U] = 0x38U;
    layout = letter::GifLayout{7U, 7U, 7U};
    CHECK(letter::count_gif_frames(bad_signature, layout) == takt::Status::kInvalidArgument);
    CHECK(layout.frames == 0U);

    // 2 × 2, packed 0x81: a global colour table of 12 bytes that is missing.
    const std::vector<std::uint8_t> missing_table{make_header(2U, 2U, 0x81U)};
    layout = letter::GifLayout{7U, 7U, 7U};
    CHECK(letter::count_gif_frames(missing_table, layout) == takt::Status::kInvalidArgument);
    CHECK(layout.frames == 0U);

    // No colour table and no block at all: no frame.
    const std::vector<std::uint8_t> no_blocks{make_header(2U, 2U, 0x00U)};
    layout = letter::GifLayout{7U, 7U, 7U};
    CHECK(letter::count_gif_frames(no_blocks, layout) == takt::Status::kInvalidArgument);
    CHECK(layout.frames == 0U);
}

TEST_CASE(gif_count_local_colour_table) {
    constexpr std::array<std::uint8_t, 22U> kLocalImage{
        0x2CU, 0x00U, 0x00U, 0x00U, 0x00U, 0x01U, 0x00U, 0x01U, 0x00U, 0x80U, 0x00U, 0x00U,
        0x00U, 0xFFU, 0xFFU, 0xFFU, 0x02U, 0x02U, 0x44U, 0x01U, 0x00U, 0x3BU};
    std::vector<std::uint8_t> local_table{make_header(1U, 1U, 0x00U)};
    local_table.insert(local_table.end(), kLocalImage.begin(), kLocalImage.end());
    letter::GifLayout layout{};
    CHECK(letter::count_gif_frames(local_table, layout) == takt::Status::kOk);
    CHECK(layout.width == 1U);
    CHECK(layout.height == 1U);
    CHECK(layout.frames == 1U);

    // The last 8 bytes gone: the data ends inside the local colour table.
    const std::vector<std::uint8_t> truncated{first_bytes(local_table, local_table.size() - 8U)};
    layout = letter::GifLayout{7U, 7U, 7U};
    CHECK(letter::count_gif_frames(truncated, layout) == takt::Status::kInvalidArgument);
    CHECK(layout.width == 0U);
    CHECK(layout.height == 0U);
    CHECK(layout.frames == 0U);
}

TEST_CASE(gif_count_frame_limit) {
    letter::GifLayout layout{};
    const std::uint32_t limit{letter::kMaxAnimationFrames};
    const std::vector<std::uint8_t> at_limit{make_image_sequence(limit, 1U, 1U)};
    CHECK(letter::count_gif_frames(at_limit, layout) == takt::Status::kOk);
    CHECK(layout.frames == letter::kMaxAnimationFrames);

    const std::vector<std::uint8_t> above_limit{make_image_sequence(limit + 1U, 1U, 1U)};
    layout = letter::GifLayout{7U, 7U, 7U};
    CHECK(letter::count_gif_frames(above_limit, layout) == takt::Status::kResourceLimit);
    CHECK(layout.width == 0U);
    CHECK(layout.height == 0U);
    CHECK(layout.frames == 0U);
}

TEST_CASE(gif_decode_the_animation) {
    const std::vector<std::uint8_t> animation{animation_gif()};
    std::vector<letter::AnimationFrame> frames{};
    REQUIRE(letter::decode_gif_animation(animation, frames) == takt::Status::kOk);
    REQUIRE(frames.size() == 3U);
    CHECK(frames[0U].delay_ms == 100U);
    CHECK(frames[1U].delay_ms == 200U);
    CHECK(frames[2U].delay_ms == 0U);

    REQUIRE(frames[0U].image.width() == 2U);
    REQUIRE(frames[0U].image.height() == 2U);
    CHECK((frames[0U].image.pixel(0U, 0U) == letter::Rgba{255U, 0U, 0U, 255U}));
    CHECK((frames[0U].image.pixel(1U, 0U) == letter::Rgba{0U, 255U, 0U, 255U}));
    CHECK((frames[0U].image.pixel(0U, 1U) == letter::Rgba{0U, 0U, 255U, 255U}));
    CHECK((frames[0U].image.pixel(1U, 1U) == letter::Rgba{255U, 255U, 255U, 255U}));

    REQUIRE(frames[1U].image.width() == 2U);
    REQUIRE(frames[1U].image.height() == 2U);
    CHECK((frames[1U].image.pixel(0U, 0U) == letter::Rgba{255U, 255U, 255U, 255U}));
    CHECK((frames[1U].image.pixel(1U, 0U) == letter::Rgba{0U, 0U, 255U, 255U}));
    CHECK((frames[1U].image.pixel(0U, 1U) == letter::Rgba{0U, 255U, 0U, 255U}));
    CHECK((frames[1U].image.pixel(1U, 1U) == letter::Rgba{255U, 0U, 0U, 255U}));

    REQUIRE(frames[2U].image.width() == 2U);
    REQUIRE(frames[2U].image.height() == 2U);
    CHECK((frames[2U].image.pixel(0U, 0U) == letter::Rgba{255U, 255U, 255U, 255U}));
    CHECK((frames[2U].image.pixel(1U, 0U) == letter::Rgba{0U, 0U, 255U, 255U}));
    CHECK((frames[2U].image.pixel(0U, 1U) == letter::Rgba{0U, 255U, 0U, 255U}));
    CHECK((frames[2U].image.pixel(1U, 1U) == letter::Rgba{0U, 255U, 0U, 255U}));
}

TEST_CASE(gif_decode_checks_sizes_before_decoding) {
    std::vector<letter::AnimationFrame> frames{};
    const std::vector<std::uint8_t> two_large_frames{make_image_sequence(2U, 8192U, 8192U)};
    CHECK(letter::decode_gif_animation(two_large_frames, frames) == takt::Status::kResourceLimit);
    CHECK(frames.empty());

    const std::vector<std::uint8_t> too_wide{make_image_sequence(1U, 40000U, 1U)};
    CHECK(letter::decode_gif_animation(too_wide, frames) == takt::Status::kResourceLimit);
    CHECK(frames.empty());
}

TEST_CASE(gif_decode_frame_count_mismatch) {
    std::vector<std::uint8_t> animation{animation_gif()};
    animation[91U] = 0x0DU;  // image 3's LZW minimum code size; stb_image accepts only 2 to 8
    letter::GifLayout layout{};
    REQUIRE(letter::count_gif_frames(animation, layout) == takt::Status::kOk);
    CHECK(layout.frames == 3U);

    std::vector<letter::AnimationFrame> frames{};
    CHECK(letter::decode_gif_animation(animation, frames) == takt::Status::kInvalidArgument);
    CHECK(frames.empty());
}

TEST_CASE(gif_decode_rejects_garbage) {
    const std::vector<std::uint8_t> garbage{0x68U, 0x65U, 0x6CU, 0x6CU, 0x6FU, 0x20U, 0x77U,
                                            0x6FU, 0x72U, 0x6CU, 0x64U, 0x2CU, 0x20U, 0x68U,
                                            0x65U, 0x6CU, 0x6CU, 0x6FU, 0x21U, 0x21U};
    std::vector<letter::AnimationFrame> frames(1U);
    CHECK(letter::decode_gif_animation(garbage, frames) == takt::Status::kInvalidArgument);
    CHECK(frames.empty());
}
