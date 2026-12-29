// Tests of letter/codec/bmp.hpp.
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "letter/codec/bmp.hpp"
#include "takt/core/status.hpp"
#include "takt/numeric/integer.hpp"
#include "test_framework.hpp"

namespace {

constexpr std::uint32_t kInfoHeader40{40U};
constexpr std::uint32_t kInfoHeader108{108U};
constexpr std::uint32_t kCompressionRgb{0U};
constexpr std::uint32_t kCompressionBitfields{3U};

// The helpers write only inside the vector. The check also tells GCC 9 at -O2 that the vector holds the bytes;
// without it, -Wnull-dereference reports the writes as a possible null pointer dereference.
void put_le16(std::vector<std::uint8_t>& bytes, const std::size_t offset, const std::uint16_t value) noexcept {
    if ((bytes.size() >= 2U) && (offset <= (bytes.size() - 2U))) {
        std::uint8_t* const target{bytes.data() + offset};
        const std::uint32_t wide{value};
        target[0U] = static_cast<std::uint8_t>(wide & 0xFFU);
        target[1U] = static_cast<std::uint8_t>((wide >> 8U) & 0xFFU);
    }
}

void put_le32(std::vector<std::uint8_t>& bytes, const std::size_t offset, const std::uint32_t value) noexcept {
    if ((bytes.size() >= 4U) && (offset <= (bytes.size() - 4U))) {
        std::uint8_t* const target{bytes.data() + offset};
        target[0U] = static_cast<std::uint8_t>(value & 0xFFU);
        target[1U] = static_cast<std::uint8_t>((value >> 8U) & 0xFFU);
        target[2U] = static_cast<std::uint8_t>((value >> 16U) & 0xFFU);
        target[3U] = static_cast<std::uint8_t>((value >> 24U) & 0xFFU);
    }
}

[[nodiscard]] std::uint16_t read_le16(const std::vector<std::uint8_t>& bytes, const std::size_t offset) noexcept {
    return static_cast<std::uint16_t>(static_cast<std::uint16_t>(bytes[offset]) |
                                      (static_cast<std::uint16_t>(bytes[offset + 1U]) << 8U));
}

[[nodiscard]] std::uint32_t read_le32(const std::vector<std::uint8_t>& bytes, const std::size_t offset) noexcept {
    return static_cast<std::uint32_t>(bytes[offset]) |
           (static_cast<std::uint32_t>(bytes[offset + 1U]) << 8U) |
           (static_cast<std::uint32_t>(bytes[offset + 2U]) << 16U) |
           (static_cast<std::uint32_t>(bytes[offset + 3U]) << 24U);
}

/// A BMP to build in memory: header fields, optional masks (for one kind or another), palette and pixel bytes.
struct BmpFile final {
    std::uint32_t info_size{kInfoHeader40};
    std::int32_t width{1};
    std::int32_t height{1};
    std::uint16_t planes{1U};
    std::uint16_t bits{24U};
    std::uint32_t compression{kCompressionRgb};
    std::uint32_t colours_used{0U};
    std::array<std::uint32_t, 4U> masks{};
    std::vector<std::uint8_t> palette{};
    std::vector<std::uint8_t> pixels{};
};

[[nodiscard]] std::vector<std::uint8_t> make_bmp(const BmpFile& file) noexcept {
    const bool masks_after_header{(file.info_size == kInfoHeader40) && (file.compression == kCompressionBitfields)};
    const std::size_t extra_masks{masks_after_header ? 12U : 0U};
    const std::size_t palette_start{14U + file.info_size};
    const std::size_t off_bits{palette_start + extra_masks + file.palette.size()};
    std::vector<std::uint8_t> data(off_bits + file.pixels.size(), 0U);
    put_le16(data, 0U, 0x4D42U);  // "BM", 'B' first
    put_le32(data, 2U, takt::saturating_narrow<std::uint32_t>(data.size()));
    put_le32(data, 10U, takt::saturating_narrow<std::uint32_t>(off_bits));
    put_le32(data, 14U, file.info_size);
    put_le32(data, 18U, static_cast<std::uint32_t>(file.width));
    put_le32(data, 22U, static_cast<std::uint32_t>(file.height));
    put_le16(data, 26U, file.planes);
    put_le16(data, 28U, file.bits);
    put_le32(data, 30U, file.compression);
    put_le32(data, 34U, takt::saturating_narrow<std::uint32_t>(file.pixels.size()));
    put_le32(data, 38U, 2835U);
    put_le32(data, 42U, 2835U);
    put_le32(data, 46U, file.colours_used);
    put_le32(data, 50U, 0U);
    if (file.info_size >= kInfoHeader108) {
        put_le32(data, 54U, file.masks[0U]);
        put_le32(data, 58U, file.masks[1U]);
        put_le32(data, 62U, file.masks[2U]);
        put_le32(data, 66U, file.masks[3U]);
    }
    if (masks_after_header) {
        put_le32(data, 54U, file.masks[0U]);
        put_le32(data, 58U, file.masks[1U]);
        put_le32(data, 62U, file.masks[2U]);
    }
    for (std::size_t index{0U}; index < file.palette.size(); ++index) {
        data[palette_start + index] = file.palette[index];
    }
    for (std::size_t index{0U}; index < file.pixels.size(); ++index) {
        data[off_bits + index] = file.pixels[index];
    }
    return data;
}

void check_rejected(const std::vector<std::uint8_t>& data, const takt::Status expected) noexcept {
    letter::Image image{};
    REQUIRE(image.reset(1U, 1U, letter::Rgba{}) == takt::Status::kOk);
    CHECK(letter::decode_bmp(data, image) == expected);
    CHECK(image.empty());
}

}  // namespace

TEST_CASE(bmp_rejects_empty_data) {
    const std::vector<std::uint8_t> data{};
    letter::Image image{};
    REQUIRE(image.reset(1U, 1U, letter::Rgba{}) == takt::Status::kOk);
    CHECK(letter::decode_bmp(data, image) == takt::Status::kInvalidArgument);
    CHECK(image.empty());
}

TEST_CASE(bmp_24_bit_bottom_up) {
    BmpFile file{};
    file.width = 2;
    file.height = 2;
    file.bits = 24U;
    // Stored bottom row first: blue, white; then the top row: red, green. Each row is padded to 8 bytes.
    file.pixels = {255U, 0U, 0U, 255U, 255U, 255U, 0U, 0U,
                   0U, 0U, 255U, 0U, 255U, 0U, 0U, 0U};
    const std::vector<std::uint8_t> data{make_bmp(file)};
    letter::Image image{};
    REQUIRE(letter::decode_bmp(data, image) == takt::Status::kOk);
    REQUIRE(image.width() == 2U);
    REQUIRE(image.height() == 2U);
    CHECK(image.pixel(0U, 0U) == (letter::Rgba{255U, 0U, 0U, 255U}));
    CHECK(image.pixel(1U, 0U) == (letter::Rgba{0U, 255U, 0U, 255U}));
    CHECK(image.pixel(0U, 1U) == (letter::Rgba{0U, 0U, 255U, 255U}));
    CHECK(image.pixel(1U, 1U) == (letter::Rgba{255U, 255U, 255U, 255U}));
}

TEST_CASE(bmp_24_bit_top_down) {
    BmpFile file{};
    file.width = 2;
    file.height = -2;
    file.bits = 24U;
    file.pixels = {255U, 0U, 0U, 255U, 255U, 255U, 0U, 0U,
                   0U, 0U, 255U, 0U, 255U, 0U, 0U, 0U};
    const std::vector<std::uint8_t> data{make_bmp(file)};
    letter::Image image{};
    REQUIRE(letter::decode_bmp(data, image) == takt::Status::kOk);
    REQUIRE(image.width() == 2U);
    REQUIRE(image.height() == 2U);
    CHECK(image.pixel(0U, 0U) == (letter::Rgba{0U, 0U, 255U, 255U}));
    CHECK(image.pixel(1U, 0U) == (letter::Rgba{255U, 255U, 255U, 255U}));
    CHECK(image.pixel(0U, 1U) == (letter::Rgba{255U, 0U, 0U, 255U}));
    CHECK(image.pixel(1U, 1U) == (letter::Rgba{0U, 255U, 0U, 255U}));
}

TEST_CASE(bmp_32_bit_ignores_the_fourth_byte) {
    BmpFile file{};
    file.bits = 32U;
    file.pixels = {10U, 20U, 30U, 0U};
    const std::vector<std::uint8_t> data{make_bmp(file)};
    letter::Image image{};
    REQUIRE(letter::decode_bmp(data, image) == takt::Status::kOk);
    CHECK(image.pixel(0U, 0U) == (letter::Rgba{30U, 20U, 10U, 255U}));
}

TEST_CASE(bmp_32_bit_bitfields_with_alpha) {
    BmpFile file{};
    file.info_size = kInfoHeader108;
    file.bits = 32U;
    file.compression = kCompressionBitfields;
    file.masks = {0x00FF0000U, 0x0000FF00U, 0x000000FFU, 0xFF000000U};
    file.pixels = {0x33U, 0x22U, 0x11U, 0x80U};
    const std::vector<std::uint8_t> data{make_bmp(file)};
    letter::Image image{};
    REQUIRE(letter::decode_bmp(data, image) == takt::Status::kOk);
    CHECK(image.pixel(0U, 0U) == (letter::Rgba{0x11U, 0x22U, 0x33U, 0x80U}));
}

TEST_CASE(bmp_16_bit_555) {
    BmpFile file{};
    file.width = 3;
    file.bits = 16U;
    file.pixels = {0x00U, 0x7CU, 0xE0U, 0x03U, 0x10U, 0x00U, 0U, 0U};
    const std::vector<std::uint8_t> data{make_bmp(file)};
    letter::Image image{};
    REQUIRE(letter::decode_bmp(data, image) == takt::Status::kOk);
    REQUIRE(image.width() == 3U);
    CHECK(image.pixel(0U, 0U) == (letter::Rgba{255U, 0U, 0U, 255U}));
    CHECK(image.pixel(1U, 0U) == (letter::Rgba{0U, 255U, 0U, 255U}));
    CHECK(image.pixel(2U, 0U) == (letter::Rgba{0U, 0U, 132U, 255U}));
}

TEST_CASE(bmp_16_bit_565_bitfields) {
    BmpFile file{};
    file.width = 3;
    file.bits = 16U;
    file.compression = kCompressionBitfields;
    file.masks = {0xF800U, 0x07E0U, 0x001FU, 0U};
    file.pixels = {0x00U, 0xF8U, 0x00U, 0x04U, 0x1FU, 0x00U, 0U, 0U};
    const std::vector<std::uint8_t> data{make_bmp(file)};
    letter::Image image{};
    REQUIRE(letter::decode_bmp(data, image) == takt::Status::kOk);
    REQUIRE(image.width() == 3U);
    CHECK(image.pixel(0U, 0U) == (letter::Rgba{255U, 0U, 0U, 255U}));
    CHECK(image.pixel(1U, 0U) == (letter::Rgba{0U, 130U, 0U, 255U}));
    CHECK(image.pixel(2U, 0U) == (letter::Rgba{0U, 0U, 255U, 255U}));
}

TEST_CASE(bmp_8_bit_palette) {
    BmpFile file{};
    file.width = 3;
    file.bits = 8U;
    file.colours_used = 2U;
    file.palette = {0U, 0U, 255U, 0U, 0U, 255U, 0U, 0U};  // red, then green
    file.pixels = {1U, 0U, 1U, 0U};
    const std::vector<std::uint8_t> data{make_bmp(file)};
    letter::Image image{};
    REQUIRE(letter::decode_bmp(data, image) == takt::Status::kOk);
    REQUIRE(image.width() == 3U);
    CHECK(image.pixel(0U, 0U) == (letter::Rgba{0U, 255U, 0U, 255U}));
    CHECK(image.pixel(1U, 0U) == (letter::Rgba{255U, 0U, 0U, 255U}));
    CHECK(image.pixel(2U, 0U) == (letter::Rgba{0U, 255U, 0U, 255U}));

    BmpFile bad{file};
    bad.pixels = {1U, 2U, 1U, 0U};
    check_rejected(make_bmp(bad), takt::Status::kInvalidArgument);
}

TEST_CASE(bmp_4_bit_palette_nibbles) {
    BmpFile file{};
    file.width = 3;
    file.bits = 4U;
    file.colours_used = 4U;
    file.palette = {0U, 0U, 0U, 0U, 0U, 0U, 255U, 0U, 0U, 255U, 0U, 0U, 255U, 0U, 0U, 0U};
    file.pixels = {0x12U, 0x30U, 0U, 0U};  // high nibble first
    const std::vector<std::uint8_t> data{make_bmp(file)};
    letter::Image image{};
    REQUIRE(letter::decode_bmp(data, image) == takt::Status::kOk);
    REQUIRE(image.width() == 3U);
    CHECK(image.pixel(0U, 0U) == (letter::Rgba{255U, 0U, 0U, 255U}));
    CHECK(image.pixel(1U, 0U) == (letter::Rgba{0U, 255U, 0U, 255U}));
    CHECK(image.pixel(2U, 0U) == (letter::Rgba{0U, 0U, 255U, 255U}));
}

TEST_CASE(bmp_1_bit_palette) {
    BmpFile file{};
    file.width = 9;
    file.bits = 1U;
    file.colours_used = 2U;
    file.palette = {0U, 0U, 0U, 0U, 255U, 255U, 255U, 0U};  // black, then white
    file.pixels = {0xA0U, 0x80U, 0U, 0U};
    const std::vector<std::uint8_t> data{make_bmp(file)};
    letter::Image image{};
    REQUIRE(letter::decode_bmp(data, image) == takt::Status::kOk);
    REQUIRE(image.width() == 9U);
    CHECK(image.pixel(0U, 0U) == (letter::Rgba{255U, 255U, 255U, 255U}));
    CHECK(image.pixel(1U, 0U) == (letter::Rgba{0U, 0U, 0U, 255U}));
    CHECK(image.pixel(2U, 0U) == (letter::Rgba{255U, 255U, 255U, 255U}));
    for (std::uint32_t x{3U}; x < 8U; ++x) {
        CHECK(image.pixel(x, 0U) == (letter::Rgba{0U, 0U, 0U, 255U}));
    }
    CHECK(image.pixel(8U, 0U) == (letter::Rgba{255U, 255U, 255U, 255U}));
}

TEST_CASE(bmp_rejects_bad_files) {
    BmpFile valid{};
    valid.pixels = {0U, 0U, 0U, 0U};
    std::vector<std::uint8_t> data{make_bmp(valid)};

    data[0U] = static_cast<std::uint8_t>('X');  // "BX"
    check_rejected(data, takt::Status::kInvalidArgument);

    data = make_bmp(valid);
    data.resize(53U);  // fewer than 54 bytes
    check_rejected(data, takt::Status::kInvalidArgument);

    data = make_bmp(valid);
    put_le32(data, 14U, 12U);  // an OS/2 info header
    check_rejected(data, takt::Status::kNotSupported);

    BmpFile rle{};
    rle.bits = 8U;
    rle.compression = 1U;  // RLE8
    rle.pixels = {0U, 0U, 0U, 0U};
    check_rejected(make_bmp(rle), takt::Status::kNotSupported);

    BmpFile two_bits{};
    two_bits.bits = 2U;
    check_rejected(make_bmp(two_bits), takt::Status::kNotSupported);

    BmpFile no_planes{valid};
    no_planes.planes = 0U;
    check_rejected(make_bmp(no_planes), takt::Status::kInvalidArgument);

    BmpFile no_height{valid};
    no_height.height = 0;
    check_rejected(make_bmp(no_height), takt::Status::kInvalidArgument);

    BmpFile no_width{valid};
    no_width.width = 0;
    check_rejected(make_bmp(no_width), takt::Status::kInvalidArgument);

    BmpFile short_pixels{};
    short_pixels.width = 2;
    short_pixels.height = 2;
    short_pixels.pixels.assign(15U, 0U);  // one byte short of 16
    check_rejected(make_bmp(short_pixels), takt::Status::kInvalidArgument);

    data = make_bmp(valid);
    put_le32(data, 10U, takt::saturating_narrow<std::uint32_t>(data.size()) + 1U);
    check_rejected(data, takt::Status::kInvalidArgument);

    BmpFile bad_mask{};
    bad_mask.bits = 32U;
    bad_mask.compression = kCompressionBitfields;
    bad_mask.masks = {0x0F0FU, 0x0000FF00U, 0x000000FFU, 0U};
    bad_mask.pixels = {0U, 0U, 0U, 0U};
    check_rejected(make_bmp(bad_mask), takt::Status::kInvalidArgument);

    BmpFile too_many_colours{};
    too_many_colours.bits = 8U;
    too_many_colours.colours_used = 300U;
    too_many_colours.pixels = {0U, 0U, 0U, 0U};
    check_rejected(make_bmp(too_many_colours), takt::Status::kInvalidArgument);

    BmpFile too_wide{};
    too_wide.width = 40000;
    check_rejected(make_bmp(too_wide), takt::Status::kResourceLimit);
}

TEST_CASE(bmp_encode_writes_the_header_and_round_trips) {
    letter::Image image{};
    REQUIRE(image.reset(3U, 2U, letter::Rgba{}) == takt::Status::kOk);
    image.set_pixel(0U, 0U, letter::Rgba{1U, 2U, 3U, 255U});
    image.set_pixel(1U, 0U, letter::Rgba{4U, 5U, 6U, 255U});
    image.set_pixel(2U, 0U, letter::Rgba{7U, 8U, 9U, 255U});
    image.set_pixel(0U, 1U, letter::Rgba{10U, 11U, 12U, 255U});
    image.set_pixel(1U, 1U, letter::Rgba{13U, 14U, 15U, 255U});
    image.set_pixel(2U, 1U, letter::Rgba{16U, 17U, 18U, 255U});
    std::vector<std::uint8_t> encoded{};
    letter::encode_bmp(image, encoded);
    REQUIRE(encoded.size() == 78U);
    CHECK(encoded[0U] == static_cast<std::uint8_t>('B'));
    CHECK(encoded[1U] == static_cast<std::uint8_t>('M'));
    CHECK(read_le32(encoded, 2U) == 78U);
    CHECK(read_le32(encoded, 10U) == 54U);
    CHECK(read_le32(encoded, 14U) == 40U);
    CHECK(read_le32(encoded, 18U) == 3U);
    CHECK(read_le32(encoded, 22U) == 2U);
    CHECK(read_le16(encoded, 26U) == 1U);
    CHECK(read_le16(encoded, 28U) == 24U);
    CHECK(read_le32(encoded, 30U) == 0U);
    CHECK(read_le32(encoded, 34U) == 24U);
    CHECK(read_le32(encoded, 38U) == 2835U);
    CHECK(read_le32(encoded, 42U) == 2835U);
    letter::Image decoded{};
    REQUIRE(letter::decode_bmp(encoded, decoded) == takt::Status::kOk);
    CHECK(decoded == image);

    std::vector<std::uint8_t> appended{0xAAU};
    const letter::Image empty{};
    letter::encode_bmp(empty, appended);
    REQUIRE(appended.size() == 1U);
    CHECK(appended[0U] == 0xAAU);
}

TEST_CASE(bmp_wide_masks_do_not_overflow) {
    BmpFile file{};
    file.bits = 32U;
    file.compression = kCompressionBitfields;
    file.masks = {0xFFFFFFFFU, 0U, 0U, 0U};
    file.pixels = {0U, 0U, 0U, 0x80U};
    std::vector<std::uint8_t> data{make_bmp(file)};
    letter::Image image{};
    REQUIRE(letter::decode_bmp(data, image) == takt::Status::kOk);
    CHECK(image.pixel(0U, 0U) == (letter::Rgba{128U, 0U, 0U, 255U}));

    file.pixels = {0xFFU, 0xFFU, 0xFFU, 0xFFU};
    data = make_bmp(file);
    REQUIRE(letter::decode_bmp(data, image) == takt::Status::kOk);
    CHECK(image.pixel(0U, 0U) == (letter::Rgba{255U, 0U, 0U, 255U}));
}

TEST_CASE(bmp_most_negative_height) {
    BmpFile file{};
    file.pixels = {0U, 0U, 0U, 0U};
    std::vector<std::uint8_t> data{make_bmp(file)};
    put_le32(data, 22U, 0x80000000U);  // height = -2147483648, top down
    check_rejected(data, takt::Status::kResourceLimit);
}

TEST_CASE(bmp_checks_in_order) {
    BmpFile no_planes{};
    no_planes.planes = 0U;
    no_planes.bits = 2U;  // planes are checked before the bits
    check_rejected(make_bmp(no_planes), takt::Status::kInvalidArgument);

    std::vector<std::uint8_t> data(18U, 0U);
    data[0U] = static_cast<std::uint8_t>('B');
    data[1U] = static_cast<std::uint8_t>('M');
    put_le32(data, 14U, 12U);  // a size of 12 is rejected before the header must fit
    check_rejected(data, takt::Status::kNotSupported);
}

TEST_CASE(bmp_short_palette) {
    BmpFile file{};
    file.width = 2;
    file.bits = 8U;
    file.colours_used = 0U;  // 256 entries asked for, only 2 fit before bfOffBits
    file.palette = {0U, 0U, 255U, 0U, 0U, 255U, 0U, 0U};  // red, then green
    file.pixels = {1U, 0U, 0U, 0U};
    std::vector<std::uint8_t> data{make_bmp(file)};
    letter::Image image{};
    REQUIRE(letter::decode_bmp(data, image) == takt::Status::kOk);
    REQUIRE(image.width() == 2U);
    CHECK(image.pixel(0U, 0U) == (letter::Rgba{0U, 255U, 0U, 255U}));
    CHECK(image.pixel(1U, 0U) == (letter::Rgba{255U, 0U, 0U, 255U}));

    file.pixels = {2U, 0U, 0U, 0U};
    data = make_bmp(file);
    check_rejected(data, takt::Status::kInvalidArgument);
}
