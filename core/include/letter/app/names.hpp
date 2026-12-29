/// @file names.hpp
/// @brief The names of the options' values, shared by the front ends: the values of the tool's options now, a
/// GUI's lists later. Each table names every enumerator exactly once (core/tests/app/test_names.cpp checks it),
/// so a new enumerator must be added here too.

#ifndef LETTER_APP_NAMES_HPP
#define LETTER_APP_NAMES_HPP

#include <array>
#include <cstddef>
#include <string_view>

#include "letter/app/convert.hpp"
#include "letter/output/writers.hpp"
#include "letter/process/adjust.hpp"
#include "letter/render/quantize.hpp"
#include "takt/core/status.hpp"

namespace letter {

/// A value of an enumeration with its name (what the user types) and a one-line summary.
template <typename E>
struct NamedValue final {
    std::string_view name;
    E value;
    std::string_view summary;
};

inline constexpr std::array<NamedValue<Mode>, 4U> kModeNames{{
    {"ramp", Mode::kRamp, "one glyph of the ramp per cell, by brightness"},
    {"edges", Mode::kEdges, "line glyphs along edges, the ramp elsewhere"},
    {"blocks", Mode::kBlocks, "half blocks, two pixels per cell (best with colour)"},
    {"braille", Mode::kBraille, "braille dots, 2 x 4 pixels per cell"},
}};

inline constexpr std::array<NamedValue<Dither>, 5U> kDitherNames{{
    {"none", Dither::kNone, "each cell to the nearest level"},
    {"floyd-steinberg", Dither::kFloydSteinberg, "error diffusion (Floyd-Steinberg)"},
    {"atkinson", Dither::kAtkinson, "error diffusion of 3/4 of the error (Atkinson)"},
    {"bayer4", Dither::kBayer4, "ordered dithering, 4 x 4 Bayer matrix"},
    {"bayer8", Dither::kBayer8, "ordered dithering, 8 x 8 Bayer matrix"},
}};

inline constexpr std::array<NamedValue<Levels>, 3U> kLevelsNames{{
    {"keep", Levels::kKeep, "the brightness as it is"},
    {"stretch", Levels::kStretch, "the 1st and 99th percentile become black and white"},
    {"equalize", Levels::kEqualize, "histogram equalisation"},
}};

inline constexpr std::array<NamedValue<ColorMode>, 4U> kColorModeNames{{
    {"none", ColorMode::kNone, "no colour"},
    {"16", ColorMode::kAnsi16, "the 16 standard terminal colours"},
    {"256", ColorMode::kAnsi256, "xterm's 256 colours"},
    {"truecolor", ColorMode::kTrueColor, "24-bit colour"},
}};

/// @return the value called @p name in @p table (names are compared exactly); kNotFound if there is none.
template <typename E, std::size_t N>
[[nodiscard]] constexpr takt::Result<E> find_value(const std::array<NamedValue<E>, N>& table,
                                                   const std::string_view name) noexcept {
    takt::Result<E> result{takt::Result<E>::failure(takt::Status::kNotFound)};
    for (std::size_t index{0U}; index < N; ++index) {
        if (table[index].name == name) {
            result = takt::Result<E>::success(table[index].value);
        }
    }
    return result;
}

/// @return the name of @p value in @p table; empty for a value outside the enumeration.
template <typename E, std::size_t N>
[[nodiscard]] constexpr std::string_view name_of(const std::array<NamedValue<E>, N>& table, const E value) noexcept {
    std::string_view name{};
    for (std::size_t index{0U}; index < N; ++index) {
        if (table[index].value == value) {
            name = table[index].name;
        }
    }
    return name;
}

}  // namespace letter

#endif  // LETTER_APP_NAMES_HPP
