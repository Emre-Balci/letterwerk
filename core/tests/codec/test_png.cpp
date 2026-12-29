// Tests of letter/codec/png.hpp: PNG encoding.
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "letter/app/convert.hpp"
#include "letter/codec/png.hpp"
#include "letter/codec/stb.hpp"
#include "letter/image/color.hpp"
#include "letter/image/image.hpp"
#include "takt/core/status.hpp"
#include "temp_directory.hpp"
#include "test_framework.hpp"

namespace {

constexpr std::array<std::uint8_t, 8U> kPngSignature{0x89U, 0x50U, 0x4EU, 0x47U, 0x0DU, 0x0AU, 0x1AU, 0x0AU};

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

[[nodiscard]] bool starts_with_png_signature(const std::vector<std::uint8_t>& bytes) noexcept {
    if (bytes.size() < kPngSignature.size()) {
        return false;
    }
    for (std::size_t index{0U}; index < kPngSignature.size(); ++index) {
        if (bytes[index] != kPngSignature[index]) {
            return false;
        }
    }
    return true;
}

}  // namespace

TEST_CASE(png_contract_empty_picture) {
    const letter::Image empty{};
    std::vector<std::uint8_t> out{1U, 2U, 3U};
    CHECK(letter::encode_png(empty, out) == takt::Status::kInvalidArgument);
    CHECK(out.empty());
    CHECK(letter::save_png("unused.png", empty) == takt::Status::kInvalidArgument);

    letter::Image image{};
    REQUIRE(image.reset(1U, 1U, letter::Rgba{}) == takt::Status::kOk);
    CHECK(letter::save_png(nullptr, image) == takt::Status::kInvalidArgument);
}

TEST_CASE(png_round_trip) {
    const letter::Image image{make_rgba_picture()};
    REQUIRE(!image.empty());
    std::vector<std::uint8_t> png{};
    REQUIRE(letter::encode_png(image, png) == takt::Status::kOk);
    CHECK(starts_with_png_signature(png));
    letter::Image decoded{};
    REQUIRE(letter::decode_stb(png, decoded) == takt::Status::kOk);
    CHECK(decoded == image);
}

TEST_CASE(png_is_8_bit_rgba) {
    const letter::Image image{make_rgba_picture()};
    REQUIRE(!image.empty());
    std::vector<std::uint8_t> png{};
    REQUIRE(letter::encode_png(image, png) == takt::Status::kOk);
    REQUIRE(png.size() >= 26U);
    CHECK(png[12U] == 0x49U);  // "IHDR"
    CHECK(png[13U] == 0x48U);
    CHECK(png[14U] == 0x44U);
    CHECK(png[15U] == 0x52U);
    CHECK(png[16U] == 0x00U);  // width 3, big-endian
    CHECK(png[17U] == 0x00U);
    CHECK(png[18U] == 0x00U);
    CHECK(png[19U] == 0x03U);
    CHECK(png[20U] == 0x00U);  // height 2, big-endian
    CHECK(png[21U] == 0x00U);
    CHECK(png[22U] == 0x00U);
    CHECK(png[23U] == 0x02U);
    CHECK(png[24U] == 8U);  // bit depth
    CHECK(png[25U] == 6U);  // colour type: RGBA
}

TEST_CASE(png_larger_picture) {
    letter::Image image{};
    REQUIRE(image.reset(300U, 200U, letter::Rgba{}) == takt::Status::kOk);
    for (std::uint32_t y{0U}; y < image.height(); ++y) {
        for (std::uint32_t x{0U}; x < image.width(); ++x) {
            const letter::Rgba color{static_cast<std::uint8_t>(x % 256U),
                                       static_cast<std::uint8_t>(y % 256U),
                                       static_cast<std::uint8_t>((x + y) % 256U), 255U};
            image.set_pixel(x, y, color);
        }
    }
    std::vector<std::uint8_t> png{};
    REQUIRE(letter::encode_png(image, png) == takt::Status::kOk);
    letter::Image decoded{};
    REQUIRE(letter::decode_stb(png, decoded) == takt::Status::kOk);
    CHECK(decoded == image);
}

TEST_CASE(png_out_is_replaced) {
    const letter::Image image{make_rgba_picture()};
    REQUIRE(!image.empty());
    std::vector<std::uint8_t> png{1U, 2U, 3U, 4U, 5U};
    REQUIRE(letter::encode_png(image, png) == takt::Status::kOk);
    CHECK(starts_with_png_signature(png));
}

TEST_CASE(png_save_writes_a_file) {
    const test::TempDirectory directory{};
    REQUIRE(directory.valid());
    const letter::Image image{make_rgba_picture()};
    REQUIRE(!image.empty());

    const std::string path{directory.entry("art.png")};
    REQUIRE(letter::save_png(path.c_str(), image) == takt::Status::kOk);
    letter::Image loaded{};
    REQUIRE(letter::load_image(path.c_str(), loaded) == takt::Status::kOk);
    CHECK(loaded == image);

    CHECK(letter::save_png(path.c_str(), image) == takt::Status::kOk);

    const std::string missing_path{directory.entry("missing/art.png")};
    CHECK(letter::save_png(missing_path.c_str(), image) == takt::Status::kNotFound);
}
