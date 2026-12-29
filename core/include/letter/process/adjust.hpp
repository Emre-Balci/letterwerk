/// @file adjust.hpp
/// @brief Brightness and contrast of the art: levels, contrast, brightness, gamma and inversion of the luminance.

#ifndef LETTER_PROCESS_ADJUST_HPP
#define LETTER_PROCESS_ADJUST_HPP

#include <cstdint>

#include "letter/process/sample_grid.hpp"
#include "takt/core/status.hpp"

namespace letter {

/// How the range of the luminance is stretched before the other adjustments.
enum class Levels : std::uint8_t {
    kKeep,      ///< unchanged
    kStretch,   ///< auto-levels: the 1st and the 99th percentile become 0 and 1
    kEqualize,  ///< histogram equalisation over 256 bins
};

/// The adjustments of the luminance; the defaults change nothing.
struct Adjustments final {
    Levels levels{Levels::kKeep};
    float contrast{1.0F};    ///< in [0, 10]: v = (v − 0.5) × contrast + 0.5
    float brightness{0.0F};  ///< in [−1, 1]: v = v + brightness
    float gamma{1.0F};       ///< in [0.1, 10]: v = v^(1 / gamma); above 1 brightens the mid-tones
    bool invert{false};      ///< v = 1 − v, for dark glyphs on a light background
};

/// Changes the luminance v of every sample of @p grid, in this order:
/// 0. v is clamped to [0, 1], and a NaN taken as 0 (resample() only gives such values; this keeps the sort and
///    the histogram below defined for any grid);
/// 1. levels, from statistics over the visible samples only (alpha ≥ kVisibleAlpha); with no visible sample, or
///    in the cases named below, this step changes nothing:
///    - kStretch: with the n visible luminances sorted ascending as s[0] … s[n − 1], lo = s[(n − 1) / 100] and
///      hi = s[(n − 1) − (n − 1) / 100] in integer division (that is floor(0.01 (n − 1)) and ceil(0.99 (n − 1)),
///      the 1st and 99th percentile); if hi − lo ≥ 1 / 255, every sample gets v = (v − lo) / (hi − lo).
///    - kEqualize: bin(v) = min(255, floor(v × 256)); cdf(k) = the number of visible samples whose bin is at most
///      k; kmin = the lowest bin of a visible sample. If cdf(kmin) < n, every sample gets
///      v = (cdf(bin(v)) − cdf(kmin)) / (n − cdf(kmin)), computed in double from the counts: it is negative for a
///      sample below kmin (an invisible one), and the clamp after step 3 makes it 0.
/// 2. contrast; 3. brightness; then v is clamped to [0, 1];
/// 4. gamma (0 stays 0); 5. invert.
/// Every step is computed in double from static_cast<double>(v) (std::pow(double, double) for gamma), and the
/// result is stored as float once, after step 5. Alpha and colour are not changed.
/// @return kOk; kInvalidArgument, with @p grid unchanged, if the grid is empty, or a field of @p adjustments is
///         outside its range or not finite (levels outside the enumeration included).
[[nodiscard]] takt::Status adjust(SampleGrid& grid, const Adjustments& adjustments) noexcept;

}  // namespace letter

#endif  // LETTER_PROCESS_ADJUST_HPP
