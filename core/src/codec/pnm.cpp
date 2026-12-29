#include "letter/codec/pnm.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

#include "letter/image/image.hpp"
#include "takt/core/assert.hpp"

namespace letter {
namespace {

constexpr std::uint64_t kMaxHeaderNumber{4294967295U};
constexpr std::uint64_t kMaxMaxval{65535U};

constexpr std::uint8_t kMagicP{0x50U};
constexpr std::uint8_t kDigitZero{0x30U};
constexpr std::uint8_t kDigitOne{0x31U};
constexpr std::uint8_t kDigitNine{0x39U};
constexpr std::uint8_t kTab{0x09U};
constexpr std::uint8_t kCarriageReturn{0x0DU};
constexpr std::uint8_t kSpace{0x20U};
constexpr std::uint8_t kCommentStart{0x23U};

constexpr std::uint8_t kBlack{0U};
constexpr std::uint8_t kWhite{255U};
constexpr std::uint8_t kOpaque{255U};

/// A position in the data, with only bound-checked reads; every caller checks at_end() or remaining() first.
class Cursor final {
public:
    explicit Cursor(const takt::Span<const std::uint8_t> data) noexcept : data_{data} {}

    [[nodiscard]] bool at_end() const noexcept {
        return offset_ >= data_.size();
    }

    /// @pre !at_end()
    [[nodiscard]] std::uint8_t current() const noexcept {
        TAKT_ASSERT(!at_end());
        return data_[offset_];
    }

    /// @pre index < remaining()
    [[nodiscard]] std::uint8_t at(const std::size_t index) const noexcept {
        TAKT_ASSERT(index < remaining());
        return data_[offset_ + index];
    }

    [[nodiscard]] std::size_t remaining() const noexcept {
        return data_.size() - offset_;
    }

    /// @pre count <= remaining()
    void advance(const std::size_t count = 1U) noexcept {
        TAKT_ASSERT(count <= remaining());
        offset_ += count;
    }

private:
    takt::Span<const std::uint8_t> data_;
    std::size_t offset_{0U};
};

[[nodiscard]] bool is_whitespace(const std::uint8_t byte) noexcept {
    return (byte == kSpace) || ((byte >= kTab) && (byte <= kCarriageReturn));
}

[[nodiscard]] bool is_digit(const std::uint8_t byte) noexcept {
    return (byte >= kDigitZero) && (byte <= kDigitNine);
}

[[nodiscard]] std::uint64_t digit_value(const std::uint8_t byte) noexcept {
    return static_cast<std::uint64_t>(byte - kDigitZero);
}

/// @return true if @p byte may follow the digits of a number.
[[nodiscard]] bool ends_number(const std::uint8_t byte) noexcept {
    return is_whitespace(byte) || (byte == kCommentStart);
}

/// Skips whitespace and comments ('#' up to and including the end of its line).
void skip_separators(Cursor& cursor) noexcept {
    bool in_comment{false};
    // Each pass consumes at least one byte, so there are at most data.size() passes.
    while (!cursor.at_end()) {
        const std::uint8_t byte{cursor.current()};
        if (in_comment) {
            cursor.advance();
            in_comment = (byte != static_cast<std::uint8_t>('\n')) && (byte != kCarriageReturn);
        } else if (is_whitespace(byte)) {
            cursor.advance();
        } else if (byte == kCommentStart) {
            cursor.advance();
            in_comment = true;
        } else {
            return;
        }
    }
}

/// Reads a decimal number: leading separators, then one or more digits, then whitespace, '#' or the end.
/// @param[out] value the number; unchanged on failure.
/// @return false if there is no number, a digit would take it above kMaxHeaderNumber, or the byte after it is bad.
[[nodiscard]] bool read_number(Cursor& cursor, std::uint64_t& value) noexcept {
    skip_separators(cursor);
    bool ok{(!cursor.at_end()) && is_digit(cursor.current())};
    std::uint64_t number{0U};
    while (ok && (!cursor.at_end()) && is_digit(cursor.current())) {
        // number <= kMaxHeaderNumber before the step, so this cannot overflow: 4294967295 * 10 + 9 < 2^64.
        number = (number * 10U) + digit_value(cursor.current());
        if (number > kMaxHeaderNumber) {
            ok = false;
        } else {
            cursor.advance();
        }
    }
    if (ok && (!cursor.at_end()) && (!ends_number(cursor.current()))) {
        ok = false;
    }
    if (ok) {
        value = number;
    }
    return ok;
}

[[nodiscard]] std::uint8_t scale_sample(const std::uint64_t sample, const std::uint64_t maxval) noexcept {
    return static_cast<std::uint8_t>(((sample * 255U) + (maxval / 2U)) / maxval);
}

[[nodiscard]] std::uint64_t read_binary_sample(Cursor& cursor, const std::size_t bytes_per_sample) noexcept {
    std::uint64_t sample{0U};
    for (std::size_t index{0U}; index < bytes_per_sample; ++index) {
        sample = (sample << 8U) | static_cast<std::uint64_t>(cursor.at(0U));
        cursor.advance();
    }
    return sample;
}

/// P4: rows of ceil(width / 8) bytes, most significant bit first; 1 is black and 0 is white.
[[nodiscard]] bool decode_bitmap(Cursor& cursor, Image& image) noexcept {
    const std::size_t width{image.width()};
    const std::size_t row_bytes{(width + 7U) / 8U};
    for (std::uint32_t y{0U}; y < image.height(); ++y) {
        if (cursor.remaining() < row_bytes) {
            return false;
        }
        for (std::uint32_t x{0U}; x < image.width(); ++x) {
            const std::uint32_t byte_value{static_cast<std::uint32_t>(cursor.at(x / 8U))};
            const std::uint32_t bit_index{7U - (x % 8U)};
            const std::uint8_t value{(((byte_value >> bit_index) & 1U) != 0U) ? kBlack : kWhite};
            image.set_pixel(x, y, Rgba{value, value, value, kOpaque});
        }
        cursor.advance(row_bytes);
    }
    return true;
}

/// P5 and P6: one byte per sample if maxval < 256, else two bytes, most significant first.
[[nodiscard]] bool decode_binary(Cursor& cursor, Image& image, const bool color,
                                 const std::uint64_t maxval) noexcept {
    const std::size_t bytes_per_sample{(maxval < 256U) ? 1U : 2U};
    const std::size_t channels{color ? 3U : 1U};
    const std::size_t width{image.width()};
    const std::size_t pixel_count{width * image.height()};
    // pixel_count is at most kMaxImagePixels, so this product (at most 6 × 2^26) fits a std::size_t.
    const std::size_t raster_bytes{pixel_count * channels * bytes_per_sample};
    if (cursor.remaining() < raster_bytes) {
        return false;
    }
    for (std::uint32_t y{0U}; y < image.height(); ++y) {
        for (std::uint32_t x{0U}; x < image.width(); ++x) {
            std::array<std::uint8_t, 3U> values{0U, 0U, 0U};
            for (std::size_t channel{0U}; channel < channels; ++channel) {
                const std::uint64_t sample{read_binary_sample(cursor, bytes_per_sample)};
                if (sample > maxval) {
                    return false;
                }
                values[channel] = scale_sample(sample, maxval);
            }
            const std::uint8_t r{values[0U]};
            const std::uint8_t g{color ? values[1U] : values[0U]};
            const std::uint8_t b{color ? values[2U] : values[0U]};
            image.set_pixel(x, y, Rgba{r, g, b, kOpaque});
        }
    }
    return true;
}

/// P1: single '0' and '1' samples, which whitespace and comments may separate; 1 is black and 0 is white.
[[nodiscard]] bool decode_text_bitmap(Cursor& cursor, Image& image) noexcept {
    for (std::uint32_t y{0U}; y < image.height(); ++y) {
        for (std::uint32_t x{0U}; x < image.width(); ++x) {
            skip_separators(cursor);
            if (cursor.at_end()) {
                return false;
            }
            const std::uint8_t sample{cursor.current()};
            if ((sample != kDigitZero) && (sample != kDigitOne)) {
                return false;
            }
            const std::uint8_t value{(sample == kDigitOne) ? kBlack : kWhite};
            image.set_pixel(x, y, Rgba{value, value, value, kOpaque});
            cursor.advance();
        }
    }
    return true;
}

/// P1, P2 and P3: numbers (or single '0'/'1' samples in P1) separated by whitespace and comments.
[[nodiscard]] bool decode_text(Cursor& cursor, Image& image, const std::uint32_t kind,
                               const std::uint64_t maxval) noexcept {
    if (kind == 1U) {
        return decode_text_bitmap(cursor, image);
    }
    const std::size_t channels{(kind == 3U) ? 3U : 1U};
    for (std::uint32_t y{0U}; y < image.height(); ++y) {
        for (std::uint32_t x{0U}; x < image.width(); ++x) {
            std::array<std::uint8_t, 3U> values{0U, 0U, 0U};
            for (std::size_t channel{0U}; channel < channels; ++channel) {
                std::uint64_t sample{0U};
                if (!read_number(cursor, sample)) {
                    return false;
                }
                if (sample > maxval) {
                    return false;
                }
                values[channel] = scale_sample(sample, maxval);
            }
            const std::uint8_t r{values[0U]};
            const std::uint8_t g{(kind == 3U) ? values[1U] : values[0U]};
            const std::uint8_t b{(kind == 3U) ? values[2U] : values[0U]};
            image.set_pixel(x, y, Rgba{r, g, b, kOpaque});
        }
    }
    return true;
}

void append_text(const std::string_view text, std::vector<std::uint8_t>& out) noexcept {
    for (const char character : text) {
        out.push_back(static_cast<std::uint8_t>(character));
    }
}

void append_decimal(std::uint32_t value, std::vector<std::uint8_t>& out) noexcept {
    std::array<std::uint8_t, 10U> digits{};
    std::size_t count{0U};
    // A std::uint32_t has at most 10 decimal digits; the value shrinks on every pass.
    while ((count == 0U) || (value > 0U)) {
        TAKT_ASSERT(count < digits.size());
        digits[count] = static_cast<std::uint8_t>(kDigitZero + (value % 10U));
        value /= 10U;
        ++count;
    }
    while (count > 0U) {
        --count;
        out.push_back(digits[count]);
    }
}

}  // namespace

takt::Status decode_pnm(const takt::Span<const std::uint8_t> data, Image& image) noexcept {
    image.clear();
    if (data.size() < 2U) {
        return takt::Status::kInvalidArgument;
    }
    if (data[0U] != kMagicP) {
        return takt::Status::kInvalidArgument;
    }
    const std::uint8_t magic_number{data[1U]};
    if ((magic_number < kDigitOne) || (magic_number > static_cast<std::uint8_t>(kDigitZero + 7U))) {
        return takt::Status::kInvalidArgument;
    }
    const std::uint32_t kind{static_cast<std::uint32_t>(magic_number - kDigitZero)};
    if (kind == 7U) {
        return takt::Status::kNotSupported;
    }
    if ((data.size() > 2U) && (!is_whitespace(data[2U])) && (data[2U] != kCommentStart)) {
        return takt::Status::kInvalidArgument;
    }

    Cursor cursor{data.subspan(2U)};
    std::uint64_t width{0U};
    if (!read_number(cursor, width)) {
        return takt::Status::kInvalidArgument;
    }
    std::uint64_t height{0U};
    if (!read_number(cursor, height)) {
        return takt::Status::kInvalidArgument;
    }
    const takt::Status size_status{check_image_size(width, height)};
    if (!takt::is_ok(size_status)) {
        return size_status;
    }

    const bool is_pbm{(kind == 1U) || (kind == 4U)};
    std::uint64_t maxval{1U};
    if (!is_pbm) {
        if (!read_number(cursor, maxval)) {
            return takt::Status::kInvalidArgument;
        }
        if ((maxval < 1U) || (maxval > kMaxMaxval)) {
            return takt::Status::kInvalidArgument;
        }
    }

    if ((kind == 4U) || (kind == 5U) || (kind == 6U)) {
        // A binary raster starts after exactly one whitespace byte; a comment here is malformed.
        if (cursor.at_end() || (!is_whitespace(cursor.current()))) {
            return takt::Status::kInvalidArgument;
        }
        cursor.advance();
    }

    const takt::Status reset_status{
        image.reset(static_cast<std::uint32_t>(width), static_cast<std::uint32_t>(height), Rgba{})};
    if (!takt::is_ok(reset_status)) {
        return reset_status;
    }

    bool decoded{false};
    switch (kind) {
        case 1U:
        case 2U:
        case 3U:
            decoded = decode_text(cursor, image, kind, maxval);
            break;
        case 4U:
            decoded = decode_bitmap(cursor, image);
            break;
        case 5U:
        case 6U:
            decoded = decode_binary(cursor, image, kind == 6U, maxval);
            break;
        default:
            decoded = false;
            break;
    }
    if (!decoded) {
        image.clear();
        return takt::Status::kInvalidArgument;
    }
    return takt::Status::kOk;
}

void encode_ppm(const Image& image, std::vector<std::uint8_t>& out) noexcept {
    if (image.empty()) {
        return;
    }
    append_text(std::string_view{"P6\n"}, out);
    append_decimal(image.width(), out);
    append_text(std::string_view{" "}, out);
    append_decimal(image.height(), out);
    append_text(std::string_view{"\n255\n"}, out);
    for (const Rgba& color : image.pixels()) {
        out.push_back(color.r);
        out.push_back(color.g);
        out.push_back(color.b);
    }
}

}  // namespace letter
