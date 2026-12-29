// Tests of letter/app/convert.hpp: format detection, image decoding and loading, and the whole pipeline.
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

#include "letter/app/convert.hpp"
#include "letter/codec/bmp.hpp"
#include "letter/codec/pnm.hpp"
#include "letter/image/color.hpp"
#include "letter/image/image.hpp"
#include "letter/render/canvas.hpp"
#include "letter/render/glyphs.hpp"
#include "takt/containers/span.hpp"
#include "takt/core/status.hpp"
#include "takt/file/whole_file.hpp"
#include "temp_directory.hpp"
#include "test_framework.hpp"

namespace {

std::vector<std::uint8_t> bytes_of(const std::string_view text) noexcept {
    std::vector<std::uint8_t> data{};
    data.reserve(text.size());
    for (const char character : text) {
        data.push_back(static_cast<std::uint8_t>(character));
    }
    return data;
}

letter::ImageFormat format_of(const std::string_view text) noexcept {
    const std::vector<std::uint8_t> data{bytes_of(text)};
    return letter::detect_format(data);
}

letter::Image uniform_image(const std::uint32_t width, const std::uint32_t height, const letter::Rgba color) noexcept {
    letter::Image image{};
    const takt::Status status{image.reset(width, height, color)};
    if (!takt::is_ok(status)) {
        return letter::Image{};
    }
    return image;
}

/// A picture whose columns left of @p dark_columns are black, the others white; all pixels opaque.
letter::Image striped_image(const std::uint32_t width, const std::uint32_t height,
                            const std::uint32_t dark_columns) noexcept {
    letter::Image image{uniform_image(width, height, letter::Rgba{255U, 255U, 255U, 255U})};
    constexpr letter::Rgba kBlack{0U, 0U, 0U, 255U};
    for (std::uint32_t y{0U}; y < image.height(); ++y) {
        for (std::uint32_t x{0U}; x < image.width(); ++x) {
            if (x < dark_columns) {
                image.set_pixel(x, y, kBlack);
            }
        }
    }
    return image;
}

std::string row_text(const letter::Canvas& canvas, const std::uint32_t row) noexcept {
    std::string text{};
    letter::append_row_glyphs(canvas, row, text);
    return text;
}

void check_bad_options(const letter::Image& image, const letter::ConvertOptions& options) noexcept {
    letter::Canvas canvas{};
    REQUIRE(canvas.reset(1U, 1U) == takt::Status::kOk);
    CHECK(letter::convert(image, options, canvas) == takt::Status::kInvalidArgument);
    CHECK(canvas.empty());
}

}  // namespace

TEST_CASE(convert_rejects_an_empty_picture) {
    const letter::Image image{};
    const letter::ConvertOptions options{};
    letter::Canvas canvas{};
    REQUIRE(canvas.reset(1U, 1U) == takt::Status::kOk);
    CHECK(letter::convert(image, options, canvas) == takt::Status::kInvalidArgument);
    CHECK(canvas.empty());
}

TEST_CASE(load_image_rejects_nullptr) {
    letter::Image image{};
    REQUIRE(image.reset(1U, 1U, letter::Rgba{}) == takt::Status::kOk);
    CHECK(letter::load_image(nullptr, image) == takt::Status::kInvalidArgument);
    CHECK(image.empty());
}

TEST_CASE(convert_detect_format) {
    CHECK(format_of("P6\n") == letter::ImageFormat::kPnm);
    CHECK(format_of("P7") == letter::ImageFormat::kPnm);
    CHECK(format_of("P0") == letter::ImageFormat::kUnknown);
    CHECK(format_of("BM") == letter::ImageFormat::kBmp);
    CHECK(format_of("PX") == letter::ImageFormat::kUnknown);
    CHECK(format_of("P") == letter::ImageFormat::kUnknown);
    CHECK(format_of("") == letter::ImageFormat::kUnknown);
    CHECK(format_of("\x89PNG\r\n\x1A\n") == letter::ImageFormat::kPng);
    CHECK(format_of("\x89PNG\r\n\x1A") == letter::ImageFormat::kUnknown);  // a byte short
    CHECK(format_of("\xFF\xD8\xFF\xE0") == letter::ImageFormat::kJpeg);
    CHECK(format_of("\xFF\xD8") == letter::ImageFormat::kUnknown);
    CHECK(format_of("GIF87a") == letter::ImageFormat::kGif);
    CHECK(format_of("GIF89a....") == letter::ImageFormat::kGif);
    CHECK(format_of("GIF88a") == letter::ImageFormat::kUnknown);
}

TEST_CASE(convert_decode_image_dispatches) {
    letter::Image image{uniform_image(2U, 2U, letter::Rgba{255U, 0U, 0U, 255U})};
    REQUIRE(!image.empty());
    image.set_pixel(1U, 0U, letter::Rgba{0U, 255U, 0U, 255U});
    image.set_pixel(0U, 1U, letter::Rgba{0U, 0U, 255U, 255U});
    image.set_pixel(1U, 1U, letter::Rgba{255U, 255U, 255U, 255U});

    std::vector<std::uint8_t> ppm{};
    letter::encode_ppm(image, ppm);
    letter::Image decoded_ppm{};
    REQUIRE(letter::decode_image(ppm, decoded_ppm) == takt::Status::kOk);
    CHECK(decoded_ppm == image);

    std::vector<std::uint8_t> bmp{};
    letter::encode_bmp(image, bmp);
    letter::Image decoded_bmp{};
    REQUIRE(letter::decode_image(bmp, decoded_bmp) == takt::Status::kOk);
    CHECK(decoded_bmp == image);

    const std::vector<std::uint8_t> webp{bytes_of("RIFF\x01\x02\x03\x04WEBP")};  // a format letterwerk lacks
    letter::Image unsupported{};
    REQUIRE(unsupported.reset(1U, 1U, letter::Rgba{}) == takt::Status::kOk);
    CHECK(letter::decode_image(webp, unsupported) == takt::Status::kNotSupported);
    CHECK(unsupported.empty());
}

TEST_CASE(convert_load_image_reads_a_file) {
    const test::TempDirectory directory{};
    REQUIRE(directory.valid());

    const letter::Image image{uniform_image(2U, 2U, letter::Rgba{10U, 20U, 30U, 255U})};
    std::vector<std::uint8_t> ppm{};
    letter::encode_ppm(image, ppm);
    const std::string path{directory.entry("picture.ppm")};
    REQUIRE(takt::write_file(path.c_str(), ppm, 0x1A4U) == takt::Status::kOk);
    letter::Image loaded{};
    REQUIRE(letter::load_image(path.c_str(), loaded) == takt::Status::kOk);
    CHECK(loaded == image);

    const std::string missing_path{directory.entry("missing.ppm")};
    letter::Image missing{};
    REQUIRE(missing.reset(1U, 1U, letter::Rgba{}) == takt::Status::kOk);
    CHECK(letter::load_image(missing_path.c_str(), missing) == takt::Status::kNotFound);
    CHECK(missing.empty());

    const std::vector<std::uint8_t> empty{};
    const std::string empty_path{directory.entry("empty.ppm")};
    REQUIRE(takt::write_file(empty_path.c_str(), empty, 0x1A4U) == takt::Status::kOk);
    letter::Image empty_image{};
    REQUIRE(empty_image.reset(1U, 1U, letter::Rgba{}) == takt::Status::kOk);
    CHECK(letter::load_image(empty_path.c_str(), empty_image) == takt::Status::kInvalidArgument);
    CHECK(empty_image.empty());

    const std::vector<std::uint8_t> hello{bytes_of("hello")};
    const std::string hello_path{directory.entry("hello.ppm")};
    REQUIRE(takt::write_file(hello_path.c_str(), hello, 0x1A4U) == takt::Status::kOk);
    letter::Image hello_image{};
    REQUIRE(hello_image.reset(1U, 1U, letter::Rgba{}) == takt::Status::kOk);
    CHECK(letter::load_image(hello_path.c_str(), hello_image) == takt::Status::kNotSupported);
    CHECK(hello_image.empty());
}

TEST_CASE(convert_ramp_mode) {
    const letter::Image image{striped_image(4U, 2U, 2U)};
    REQUIRE(!image.empty());
    letter::ConvertOptions options{};
    options.columns = 4U;
    options.rows = 2U;
    letter::Canvas canvas{};
    REQUIRE(letter::convert(image, options, canvas) == takt::Status::kOk);
    REQUIRE(canvas.columns() == 4U);
    REQUIRE(canvas.rows() == 2U);
    CHECK(row_text(canvas, 0U) == std::string_view{"  @@"});
    CHECK(row_text(canvas, 1U) == std::string_view{"  @@"});
}

TEST_CASE(convert_fits_rows) {
    const letter::Image image{uniform_image(8U, 4U, letter::Rgba{255U, 255U, 255U, 255U})};
    REQUIRE(!image.empty());
    letter::ConvertOptions options{};
    options.columns = 4U;
    options.rows = 0U;
    options.cell_aspect = 0.5F;
    letter::Canvas canvas{};
    REQUIRE(letter::convert(image, options, canvas) == takt::Status::kOk);
    CHECK(canvas.columns() == 4U);
    CHECK(canvas.rows() == 1U);
}

TEST_CASE(convert_invert) {
    const letter::Image image{uniform_image(2U, 1U, letter::Rgba{0U, 0U, 0U, 255U})};
    REQUIRE(!image.empty());
    letter::ConvertOptions options{};
    options.columns = 2U;
    options.rows = 1U;
    options.adjustments.invert = true;
    letter::Canvas canvas{};
    REQUIRE(letter::convert(image, options, canvas) == takt::Status::kOk);
    REQUIRE(canvas.columns() == 2U);
    REQUIRE(canvas.rows() == 1U);
    CHECK(row_text(canvas, 0U) == std::string_view{"@@"});
}

TEST_CASE(convert_braille_mode) {
    const letter::Image image{uniform_image(2U, 4U, letter::Rgba{255U, 255U, 255U, 255U})};
    REQUIRE(!image.empty());
    letter::ConvertOptions options{};
    options.columns = 1U;
    options.rows = 1U;
    options.mode = letter::Mode::kBraille;
    letter::Canvas canvas{};
    REQUIRE(letter::convert(image, options, canvas) == takt::Status::kOk);
    REQUIRE(canvas.columns() == 1U);
    REQUIRE(canvas.rows() == 1U);
    CHECK(canvas.at(0U, 0U).glyph == U'\u28FF');
}

TEST_CASE(convert_blocks_mode) {
    letter::Image image{};
    REQUIRE(image.reset(1U, 2U, letter::Rgba{255U, 0U, 0U, 255U}) == takt::Status::kOk);
    image.set_pixel(0U, 1U, letter::Rgba{0U, 0U, 255U, 255U});
    letter::ConvertOptions options{};
    options.columns = 1U;
    options.rows = 1U;
    options.mode = letter::Mode::kBlocks;
    options.block_color = true;
    letter::Canvas canvas{};
    REQUIRE(letter::convert(image, options, canvas) == takt::Status::kOk);
    REQUIRE(canvas.columns() == 1U);
    REQUIRE(canvas.rows() == 1U);
    const letter::Cell& cell{canvas.at(0U, 0U)};
    CHECK(cell.glyph == letter::kGlyphUpperHalf);
    CHECK((cell.foreground == letter::Rgb{255U, 0U, 0U}));
    CHECK((cell.background == letter::Rgb{0U, 0U, 255U}));
    CHECK(cell.has_background);
}

TEST_CASE(convert_edges_mode) {
    const letter::Image image{striped_image(4U, 3U, 2U)};
    REQUIRE(!image.empty());
    letter::ConvertOptions options{};
    options.columns = 4U;
    options.rows = 3U;
    options.mode = letter::Mode::kEdges;
    options.edge_threshold = 0.25F;
    options.edge_fill = true;
    letter::Canvas canvas{};
    REQUIRE(letter::convert(image, options, canvas) == takt::Status::kOk);
    REQUIRE(canvas.columns() == 4U);
    REQUIRE(canvas.rows() == 3U);
    for (std::uint32_t row{0U}; row < canvas.rows(); ++row) {
        CHECK(row_text(canvas, row) == std::string_view{" ||@"});
    }
}

TEST_CASE(convert_transparent_picture_is_blank) {
    const letter::Image image{uniform_image(2U, 2U, letter::Rgba{255U, 255U, 255U, 0U})};
    REQUIRE(!image.empty());
    letter::ConvertOptions options{};
    options.columns = 2U;
    options.rows = 2U;
    letter::Canvas canvas{};
    REQUIRE(letter::convert(image, options, canvas) == takt::Status::kOk);
    REQUIRE(canvas.columns() == 2U);
    REQUIRE(canvas.rows() == 2U);
    for (std::uint32_t row{0U}; row < canvas.rows(); ++row) {
        for (std::uint32_t column{0U}; column < canvas.columns(); ++column) {
            CHECK((canvas.at(column, row) == letter::Cell{}));
        }
    }
}

TEST_CASE(convert_rejects_bad_options) {
    const letter::Image image{uniform_image(2U, 2U, letter::Rgba{255U, 255U, 255U, 255U})};
    REQUIRE(!image.empty());

    letter::ConvertOptions options{};
    options.columns = 0U;
    check_bad_options(image, options);

    options = letter::ConvertOptions{};
    options.columns = 1025U;
    check_bad_options(image, options);

    options = letter::ConvertOptions{};
    options.rows = 1025U;
    check_bad_options(image, options);

    options = letter::ConvertOptions{};
    options.cell_aspect = 0.05F;
    check_bad_options(image, options);

    options = letter::ConvertOptions{};
    options.edge_threshold = 0.0F;
    check_bad_options(image, options);

    options = letter::ConvertOptions{};
    options.mode = static_cast<letter::Mode>(9U);
    check_bad_options(image, options);

    options = letter::ConvertOptions{};
    options.adjustments.gamma = 0.0F;
    check_bad_options(image, options);
}

TEST_CASE(convert_checks_options_whatever_the_mode) {
    const letter::Image image{uniform_image(2U, 2U, letter::Rgba{255U, 255U, 255U, 255U})};
    REQUIRE(!image.empty());

    letter::ConvertOptions options{};
    options.mode = letter::Mode::kRamp;
    options.edge_threshold = 0.0F;
    check_bad_options(image, options);

    options = letter::ConvertOptions{};
    options.rows = 20U;
    options.cell_aspect = std::numeric_limits<float>::quiet_NaN();
    check_bad_options(image, options);

    options = letter::ConvertOptions{};
    options.mode = letter::Mode::kBlocks;
    options.block_color = true;
    options.dither = static_cast<letter::Dither>(9U);
    check_bad_options(image, options);
}
