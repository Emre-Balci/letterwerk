// Tests of letter/codec/stb.hpp: PNG, JPEG and GIF through stb_image.
#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

#include "letter/app/convert.hpp"
#include "letter/codec/stb.hpp"
#include "letter/image/color.hpp"
#include "letter/image/image.hpp"
#include "takt/core/status.hpp"
#include "stb_image_write.h"
#include "test_framework.hpp"

namespace {

void append_bytes(void* const context, void* const data, const int size) noexcept {
    if (size <= 0) {
        return;
    }
    auto* const bytes{static_cast<std::vector<std::uint8_t>*>(context)};
    const auto* const first{static_cast<const std::uint8_t*>(data)};
    const std::size_t count{static_cast<std::size_t>(size)};
    bytes->insert(bytes->end(), first, first + count);
}

[[nodiscard]] int encode_png(std::vector<std::uint8_t>& bytes, const std::uint32_t width,
                             const std::uint32_t height, const int components, const void* const pixels,
                             const int stride_in_bytes) noexcept {
    bytes.clear();
    return stbi_write_png_to_func(append_bytes, &bytes, static_cast<int>(width), static_cast<int>(height), components,
                                  pixels, stride_in_bytes);
}

[[nodiscard]] int encode_jpeg(std::vector<std::uint8_t>& bytes, const std::uint32_t width,
                              const std::uint32_t height, const int components, const void* const pixels,
                              const int quality) noexcept {
    bytes.clear();
    return stbi_write_jpg_to_func(append_bytes, &bytes, static_cast<int>(width), static_cast<int>(height), components,
                                  pixels, quality);
}

/// Writes @p image as a PNG of four components.
[[nodiscard]] bool write_rgba_png(const letter::Image& image, std::vector<std::uint8_t>& bytes) noexcept {
    const int stride{static_cast<int>(image.width() * 4U)};
    return encode_png(bytes, image.width(), image.height(), 4, image.pixels().data(), stride) != 0;
}

[[nodiscard]] std::vector<std::uint8_t> bytes_of(const std::string_view text) noexcept {
    std::vector<std::uint8_t> data{};
    data.reserve(text.size());
    for (const char character : text) {
        data.push_back(static_cast<std::uint8_t>(character));
    }
    return data;
}

constexpr std::array<letter::Rgba, 6U> kColors{
    letter::Rgba{255U, 0U, 0U, 0U},    letter::Rgba{0U, 255U, 0U, 128U},
    letter::Rgba{0U, 0U, 255U, 255U},  letter::Rgba{10U, 20U, 30U, 64U},
    letter::Rgba{40U, 50U, 60U, 200U}, letter::Rgba{70U, 80U, 90U, 255U},
};

/// The 3 × 2 RGBA picture of the round-trip tests: six different colours and alphas 0, 128 and 255.
[[nodiscard]] letter::Image make_rgba_picture() noexcept {
    letter::Image image{};
    const takt::Status status{image.reset(3U, 2U, letter::Rgba{})};
    if (!takt::is_ok(status)) {
        return letter::Image{};
    }
    for (std::uint32_t y{0U}; y < image.height(); ++y) {
        for (std::uint32_t x{0U}; x < image.width(); ++x) {
            image.set_pixel(x, y, kColors[(static_cast<std::size_t>(y) * image.width()) + x]);
        }
    }
    return image;
}

/// An 8 × 8 RGB picture, all (200, 100, 50).
[[nodiscard]] std::vector<std::uint8_t> make_rgb_picture() noexcept {
    std::vector<std::uint8_t> rgb(std::size_t{8U} * 8U * 3U);
    for (std::size_t pixel{0U}; pixel < (std::size_t{8U} * 8U); ++pixel) {
        rgb[pixel * 3U] = 200U;
        rgb[(pixel * 3U) + 1U] = 100U;
        rgb[(pixel * 3U) + 2U] = 50U;
    }
    return rgb;
}

}  // namespace

TEST_CASE(stb_rejects_empty_data) {
    const std::vector<std::uint8_t> data{};
    letter::Image image{};
    REQUIRE(image.reset(1U, 1U, letter::Rgba{}) == takt::Status::kOk);
    CHECK(letter::decode_stb(data, image) == takt::Status::kInvalidArgument);
    CHECK(image.empty());
}

TEST_CASE(stb_png_rgba_round_trip) {
    const letter::Image expected{make_rgba_picture()};
    REQUIRE(!expected.empty());
    std::vector<std::uint8_t> png{};
    REQUIRE(write_rgba_png(expected, png));
    letter::Image decoded{};
    REQUIRE(letter::decode_stb(png, decoded) == takt::Status::kOk);
    CHECK(decoded.width() == 3U);
    CHECK(decoded.height() == 2U);
    CHECK(decoded == expected);
}

TEST_CASE(stb_png_gray) {
    const std::array<std::uint8_t, 2U> gray{0U, 200U};
    std::vector<std::uint8_t> png{};
    REQUIRE(encode_png(png, 2U, 1U, 1, gray.data(), 2) != 0);
    letter::Image decoded{};
    REQUIRE(letter::decode_stb(png, decoded) == takt::Status::kOk);
    REQUIRE(decoded.width() == 2U);
    REQUIRE(decoded.height() == 1U);
    CHECK((decoded.pixel(0U, 0U) == letter::Rgba{0U, 0U, 0U, 255U}));
    CHECK((decoded.pixel(1U, 0U) == letter::Rgba{200U, 200U, 200U, 255U}));
}

TEST_CASE(stb_jpeg_is_close) {
    const std::vector<std::uint8_t> rgb{make_rgb_picture()};
    std::vector<std::uint8_t> jpeg{};
    REQUIRE(encode_jpeg(jpeg, 8U, 8U, 3, rgb.data(), 100) != 0);
    letter::Image decoded{};
    REQUIRE(letter::decode_stb(jpeg, decoded) == takt::Status::kOk);
    REQUIRE(decoded.width() == 8U);
    REQUIRE(decoded.height() == 8U);
    for (std::uint32_t y{0U}; y < decoded.height(); ++y) {
        for (std::uint32_t x{0U}; x < decoded.width(); ++x) {
            const letter::Rgba color{decoded.pixel(x, y)};
            const int red{static_cast<int>(color.r)};
            const int green{static_cast<int>(color.g)};
            const int blue{static_cast<int>(color.b)};
            CHECK((red >= 192) && (red <= 208));
            CHECK((green >= 92) && (green <= 108));
            CHECK((blue >= 42) && (blue <= 58));
            CHECK(color.a == 255U);
        }
    }
}

TEST_CASE(stb_gif_transparent) {
    constexpr std::array<std::uint8_t, 42U> kTransparentGif{
        0x47U, 0x49U, 0x46U, 0x38U, 0x39U, 0x61U, 0x01U, 0x00U, 0x01U, 0x00U, 0x80U,
        0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0xFFU, 0xFFU, 0xFFU, 0x21U, 0xF9U, 0x04U,
        0x01U, 0x00U, 0x00U, 0x00U, 0x00U, 0x2CU, 0x00U, 0x00U, 0x00U, 0x00U, 0x01U,
        0x00U, 0x01U, 0x00U, 0x00U, 0x02U, 0x01U, 0x44U, 0x00U, 0x3BU,
    };
    letter::Image decoded{};
    REQUIRE(letter::decode_stb(kTransparentGif, decoded) == takt::Status::kOk);
    REQUIRE(decoded.width() == 1U);
    REQUIRE(decoded.height() == 1U);
    CHECK(decoded.pixel(0U, 0U).a == 0U);

    // The same GIF without its graphic control extension: the pixel is then opaque.
    std::vector<std::uint8_t> opaque{kTransparentGif.begin(), kTransparentGif.end()};
    opaque.erase(opaque.begin() + 19, opaque.begin() + 27);
    letter::Image opaque_decoded{};
    REQUIRE(letter::decode_stb(opaque, opaque_decoded) == takt::Status::kOk);
    REQUIRE(opaque_decoded.width() == 1U);
    REQUIRE(opaque_decoded.height() == 1U);
    CHECK((opaque_decoded.pixel(0U, 0U) == letter::Rgba{0U, 0U, 0U, 255U}));
}

TEST_CASE(stb_rejects_garbage) {
    std::vector<std::uint8_t> garbage{0x89U, 0x50U, 0x4EU, 0x47U, 0x0DU, 0x0AU, 0x1AU, 0x0AU};
    garbage.insert(garbage.end(), 20U, 0x55U);
    letter::Image image{};
    REQUIRE(image.reset(1U, 1U, letter::Rgba{}) == takt::Status::kOk);
    CHECK(letter::decode_stb(garbage, image) == takt::Status::kInvalidArgument);
    CHECK(image.empty());

    const std::vector<std::uint8_t> hello{bytes_of("hello world")};
    REQUIRE(image.reset(1U, 1U, letter::Rgba{}) == takt::Status::kOk);
    CHECK(letter::decode_stb(hello, image) == takt::Status::kInvalidArgument);
    CHECK(image.empty());
}

TEST_CASE(stb_truncated_body) {
    const letter::Image expected{make_rgba_picture()};
    REQUIRE(!expected.empty());
    std::vector<std::uint8_t> png{};
    REQUIRE(write_rgba_png(expected, png));
    png.resize(png.size() / 2U);
    letter::Image image{};
    REQUIRE(image.reset(1U, 1U, letter::Rgba{}) == takt::Status::kOk);
    CHECK(letter::decode_stb(png, image) == takt::Status::kInvalidArgument);
    CHECK(image.empty());
}

TEST_CASE(stb_size_is_checked_before_decoding) {
    const letter::Image expected{make_rgba_picture()};
    REQUIRE(!expected.empty());
    std::vector<std::uint8_t> png{};
    REQUIRE(write_rgba_png(expected, png));
    REQUIRE(png.size() >= 20U);
    // The IHDR width is four big-endian bytes at offset 16; 40000 is above kMaxImageSide.
    png[16U] = 0x00U;
    png[17U] = 0x00U;
    png[18U] = 0x9CU;
    png[19U] = 0x40U;
    letter::Image image{};
    REQUIRE(image.reset(1U, 1U, letter::Rgba{}) == takt::Status::kOk);
    CHECK(letter::decode_stb(png, image) == takt::Status::kResourceLimit);
    CHECK(image.empty());
}

TEST_CASE(stb_through_decode_image) {
    const letter::Image expected{make_rgba_picture()};
    REQUIRE(!expected.empty());
    std::vector<std::uint8_t> png{};
    REQUIRE(write_rgba_png(expected, png));
    letter::Image png_decoded{};
    REQUIRE(letter::decode_image(png, png_decoded) == takt::Status::kOk);
    CHECK(png_decoded == expected);

    const std::vector<std::uint8_t> rgb{make_rgb_picture()};
    std::vector<std::uint8_t> jpeg{};
    REQUIRE(encode_jpeg(jpeg, 8U, 8U, 3, rgb.data(), 100) != 0);
    letter::Image jpeg_decoded{};
    REQUIRE(letter::decode_image(jpeg, jpeg_decoded) == takt::Status::kOk);
    CHECK(jpeg_decoded.width() == 8U);
    CHECK(jpeg_decoded.height() == 8U);
}
