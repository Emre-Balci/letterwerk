#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "letter/app/names.hpp"
#include "takt/core/status.hpp"
#include "test_framework.hpp"

namespace {

/// @return true if @p table has one entry per enumerator 0 … enumerators − 1, each named once, and no name twice.
template <typename E, std::size_t N>
bool names_each_once(const std::array<letter::NamedValue<E>, N>& table, const std::uint8_t enumerators) noexcept {
    bool ok{N == enumerators};
    for (std::uint8_t raw{0U}; ok && (raw < enumerators); ++raw) {
        std::size_t count{0U};
        for (const letter::NamedValue<E>& named : table) {
            if (named.value == static_cast<E>(raw)) {
                ++count;
            }
        }
        ok = count == 1U;
    }
    for (std::size_t first{0U}; ok && (first < N); ++first) {
        ok = (!table[first].name.empty()) && (!table[first].summary.empty());
        for (std::size_t second{first + 1U}; ok && (second < N); ++second) {
            ok = table[first].name != table[second].name;
        }
    }
    return ok;
}

}  // namespace

TEST_CASE(names_name_every_enumerator_once) {
    CHECK(names_each_once(letter::kModeNames, 4U));
    CHECK(names_each_once(letter::kDitherNames, 5U));
    CHECK(names_each_once(letter::kLevelsNames, 3U));
    CHECK(names_each_once(letter::kColorModeNames, 4U));
}

TEST_CASE(names_find_value_and_name_of) {
    const takt::Result<letter::Dither> dither{letter::find_value(letter::kDitherNames, "atkinson")};
    CHECK(dither.has_value() && (dither.value() == letter::Dither::kAtkinson));
    const takt::Result<letter::Mode> mode{letter::find_value(letter::kModeNames, "braille")};
    CHECK(mode.has_value() && (mode.value() == letter::Mode::kBraille));
    CHECK(letter::find_value(letter::kModeNames, "Braille").status() == takt::Status::kNotFound);
    CHECK(letter::find_value(letter::kLevelsNames, "").status() == takt::Status::kNotFound);
    CHECK(letter::name_of(letter::kColorModeNames, letter::ColorMode::kTrueColor) == std::string_view{"truecolor"});
    CHECK(letter::name_of(letter::kLevelsNames, letter::Levels::kStretch) == std::string_view{"stretch"});
    CHECK(letter::name_of(letter::kModeNames, static_cast<letter::Mode>(9)).empty());
}
