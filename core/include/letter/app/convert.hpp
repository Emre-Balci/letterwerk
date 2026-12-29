/// @file convert.hpp
/// @brief The facade that front ends use: loading a picture file, and the whole pipeline from a picture to the
/// art (docs/ARCHITECTURE.md draws it).

#ifndef LETTER_APP_CONVERT_HPP
#define LETTER_APP_CONVERT_HPP

#include <cstdint>

#include "letter/image/image.hpp"
#include "letter/process/adjust.hpp"
#include "letter/process/resample.hpp"
#include "letter/render/canvas.hpp"
#include "letter/render/quantize.hpp"
#include "letter/render/ramp.hpp"
#include "takt/containers/span.hpp"
#include "takt/core/status.hpp"

namespace letter {

/// The picture formats that decode_image() knows.
enum class ImageFormat : std::uint8_t {
    kUnknown,
    kPnm,   ///< Netpbm: "P1" to "P7" (P7 is then refused by decode_pnm())
    kBmp,   ///< Windows bitmap: "BM"
    kPng,   ///< PNG: the 8-byte signature 89 50 4E 47 0D 0A 1A 0A
    kJpeg,  ///< JPEG: FF D8 FF
    kGif,   ///< GIF: "GIF87a" or "GIF89a"
};

/// @return the format of @p data by its first bytes: 'P' followed by '1' to '7' → kPnm; "BM" → kBmp; the PNG
///         signature → kPng; FF D8 FF → kJpeg; "GIF87a" or "GIF89a" → kGif; anything else, or too few bytes
///         for a signature, → kUnknown.
[[nodiscard]] ImageFormat detect_format(takt::Span<const std::uint8_t> data) noexcept;

/// Decodes @p data with the decoder of detect_format(): decode_pnm(), decode_bmp(), or decode_stb() for PNG,
/// JPEG and GIF.
/// @param[out] image the picture; empty on error.
/// @return the decoder's status; kNotSupported for kUnknown.
[[nodiscard]] takt::Status decode_image(takt::Span<const std::uint8_t> data, Image& image) noexcept;

/// Reads the file @p path (UTF-8, on Windows too) and decodes it with decode_image(). Uses takt::file_size(),
/// then takt::read_file() into a buffer of that size, and decodes only the bytes that read_file() returned: a
/// file that grew in between gives read_file()'s kOutOfRange, one that shrank decodes what is left (0 bytes give
/// kInvalidArgument, as an empty file).
/// @param[out] image the picture; empty on error.
/// @return kOk; kInvalidArgument for nullptr or an empty file; kResourceLimit for a file larger than
///         kMaxImageFileBytes; the errors of file_size() and read_file() (kNotFound, kPermissionDenied, …);
///         decode_image()'s status.
[[nodiscard]] takt::Status load_image(const char* path, Image& image) noexcept;

/// How samples become glyphs (render/glyphs.hpp).
enum class Mode : std::uint8_t {
    kRamp,     ///< one sample per cell, a ramp glyph for its brightness
    kEdges,    ///< one sample per cell, line glyphs along edges
    kBlocks,   ///< two samples per cell, half blocks
    kBraille,  ///< 2 × 4 samples per cell, braille dots
};

/// The options of convert(); the defaults make an 80-column ramp picture.
struct ConvertOptions final {
    std::uint32_t columns{80U};             ///< cells per row: 1 to kMaxCanvasSide
    std::uint32_t rows{0U};                 ///< 0: fit_rows() from the picture and cell_aspect; else the rows
    float cell_aspect{kDefaultCellAspect};  ///< width / height of a character cell, within [0.1, 10]
    Mode mode{Mode::kRamp};
    Ramp ramp{};                            ///< glyphs of kRamp and kEdges
    Dither dither{Dither::kNone};
    Adjustments adjustments{};
    float edge_threshold{0.25F};            ///< kEdges: the gradient magnitude of an edge, within (0, 1.5]
    bool edge_fill{true};                   ///< kEdges: ramp glyphs where there is no edge (else spaces)
    /// kBlocks: two colours per cell (else blocks on and off). It needs an output with colour (write_text() with
    /// a ColorMode other than kNone, or write_html() with colour): without colour every visible cell is the same
    /// '▀'. adjustments and dither do not apply to it, because render_blocks() then reads only alpha and colour.
    /// Front ends set it to false for plain text.
    bool block_color{true};
};

/// The whole pipeline, from a picture to the art:
/// 1. the rows: options.rows, or fit_rows(width, height, columns, cell_aspect) when it is 0;
/// 2. the samples per cell, sx × sy: 1 × 1 for kRamp and kEdges, 1 × 2 for kBlocks, 2 × 4 for kBraille;
///    resample(image, columns × sx, rows × sy);
/// 3. adjust(grid, options.adjustments);
/// 4. quantize(grid, L, options.dither) with L = static_cast<std::uint32_t>(ramp.size()) for kRamp and kEdges,
///    and 2 for kBraille and for kBlocks without block_color (kBlocks with block_color does not quantise);
/// 5. render_ramp(), render_edges(edge_threshold, edge_fill), render_blocks(block_color) or render_braille()
///    into @p canvas, which has columns × rows cells.
/// @param[out] canvas the art; empty on error.
/// @return kOk; kInvalidArgument, checked before any step and whatever the mode and rows, for an empty picture
///         or an option out of range: columns 0 or above kMaxCanvasSide, rows above kMaxCanvasSide, cell_aspect
///         not within [0.1, 10], edge_threshold not within (0, 1.5], mode or dither not an enumerator, or an
///         adjustment that adjust() refuses; otherwise the first error of the steps.
[[nodiscard]] takt::Status convert(const Image& image, const ConvertOptions& options, Canvas& canvas) noexcept;

}  // namespace letter

#endif  // LETTER_APP_CONVERT_HPP
