#include "letter/text/utf8.hpp"

#include <array>
#include <cstdint>

namespace letter {
namespace {

/// @return the length of the sequence that @p lead starts, or 0 for a byte that cannot start one: a
///         continuation byte (0x80 to 0xBF), a lead of an overlong two-byte form (0xC0, 0xC1), or 0xF5 to 0xFF.
std::size_t sequence_length(const std::uint8_t lead) noexcept {
    std::size_t length{0U};
    if (lead < 0x80U) {
        length = 1U;
    } else if ((lead >= 0xC2U) && (lead <= 0xDFU)) {
        length = 2U;
    } else if ((lead >= 0xE0U) && (lead <= 0xEFU)) {
        length = 3U;
    } else if ((lead >= 0xF0U) && (lead <= 0xF4U)) {
        length = 4U;
    }
    return length;
}

}  // namespace

takt::Status append_utf8(const char32_t code_point, std::string& text) noexcept {
    takt::Status status{takt::Status::kOk};
    const auto value{static_cast<std::uint32_t>(code_point)};
    if (!is_scalar_value(code_point)) {
        status = takt::Status::kInvalidArgument;
    } else if (value < 0x80U) {
        text.push_back(static_cast<char>(value));
    } else if (value < 0x800U) {
        text.push_back(static_cast<char>(0xC0U | (value >> 6U)));
        text.push_back(static_cast<char>(0x80U | (value & 0x3FU)));
    } else if (value < 0x10000U) {
        text.push_back(static_cast<char>(0xE0U | (value >> 12U)));
        text.push_back(static_cast<char>(0x80U | ((value >> 6U) & 0x3FU)));
        text.push_back(static_cast<char>(0x80U | (value & 0x3FU)));
    } else {
        text.push_back(static_cast<char>(0xF0U | (value >> 18U)));
        text.push_back(static_cast<char>(0x80U | ((value >> 12U) & 0x3FU)));
        text.push_back(static_cast<char>(0x80U | ((value >> 6U) & 0x3FU)));
        text.push_back(static_cast<char>(0x80U | (value & 0x3FU)));
    }
    return status;
}

takt::Result<char32_t> next_code_point(const std::string_view text, std::size_t& offset) noexcept {
    // The smallest value of a sequence of each length: anything below is an overlong encoding.
    constexpr std::array<std::uint32_t, 5U> kMinimum{0U, 0U, 0x80U, 0x800U, 0x10000U};
    takt::Result<char32_t> result{takt::Result<char32_t>::failure(takt::Status::kInvalidArgument)};
    if (offset >= text.size()) {
        result = takt::Result<char32_t>::failure(takt::Status::kOutOfRange);
    } else {
        const auto lead{static_cast<std::uint8_t>(text[offset])};
        const std::size_t length{sequence_length(lead)};
        if ((length > 0U) && (length <= (text.size() - offset))) {
            std::uint32_t value{lead};
            if (length > 1U) {
                value &= (0x7FU >> length);  // the payload bits of the lead byte
            }
            bool valid{true};
            for (std::size_t index{1U}; valid && (index < length); ++index) {
                const auto byte{static_cast<std::uint8_t>(text[offset + index])};
                valid = (byte & 0xC0U) == 0x80U;
                value = (value << 6U) | (byte & 0x3FU);
            }
            if (valid && (value >= kMinimum[length]) && is_scalar_value(static_cast<char32_t>(value))) {
                result = takt::Result<char32_t>::success(static_cast<char32_t>(value));
                offset += length;
            }
        }
    }
    return result;
}

takt::Result<std::size_t> code_point_count(const std::string_view text) noexcept {
    std::size_t count{0U};
    std::size_t offset{0U};
    bool valid{true};
    // Each pass moves offset forward by at least one byte or stops, so there are at most text.size() passes.
    while (valid && (offset < text.size())) {
        valid = next_code_point(text, offset).has_value();
        if (valid) {
            ++count;
        }
    }
    return valid ? takt::Result<std::size_t>::success(count)
                 : takt::Result<std::size_t>::failure(takt::Status::kInvalidArgument);
}

}  // namespace letter
