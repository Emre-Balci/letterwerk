/// @file canvas.hpp
/// @brief The art itself: a grid of character cells, each a glyph with its colours.

#ifndef LETTER_RENDER_CANVAS_HPP
#define LETTER_RENDER_CANVAS_HPP

#include <cstdint>
#include <string>
#include <vector>

#include "letter/image/color.hpp"
#include "takt/core/status.hpp"

namespace letter {

/// One character cell of the art.
struct Cell final {
    char32_t glyph{U' '};        ///< a Unicode scalar value that is not a control character
    Rgb foreground{};            ///< the glyph's colour, for outputs with colour
    Rgb background{};            ///< the colour behind the glyph, only if has_background
    bool has_background{false};
};

[[nodiscard]] constexpr bool operator==(const Cell& lhs, const Cell& rhs) noexcept {
    return (lhs.glyph == rhs.glyph) && (lhs.foreground == rhs.foreground) && (lhs.background == rhs.background) &&
           (lhs.has_background == rhs.has_background);
}

[[nodiscard]] constexpr bool operator!=(const Cell& lhs, const Cell& rhs) noexcept {
    return !(lhs == rhs);
}

/// @return true for a cell that shows nothing in any output: a space without background.
[[nodiscard]] constexpr bool is_blank(const Cell& cell) noexcept {
    return (cell.glyph == U' ') && !cell.has_background;
}

/// The art: columns × rows cells, row by row from the top. A new or reset canvas holds Cell{} everywhere.
class Canvas final {
public:
    Canvas() noexcept = default;

    /// Makes the canvas @p columns × @p rows cells, all Cell{}.
    /// @return kOk; kInvalidArgument if a side is 0; kResourceLimit if a side is above kMaxCanvasSide. On error
    ///         the canvas is empty.
    [[nodiscard]] takt::Status reset(std::uint32_t columns, std::uint32_t rows) noexcept;

    /// Makes the canvas empty (0 × 0).
    void clear() noexcept;

    [[nodiscard]] std::uint32_t columns() const noexcept {
        return columns_;
    }

    [[nodiscard]] std::uint32_t rows() const noexcept {
        return rows_;
    }

    [[nodiscard]] bool empty() const noexcept {
        return cells_.empty();
    }

    /// @pre column < columns() and row < rows()
    [[nodiscard]] const Cell& at(std::uint32_t column, std::uint32_t row) const noexcept;

    /// @pre column < columns() and row < rows()
    [[nodiscard]] Cell& at(std::uint32_t column, std::uint32_t row) noexcept;

private:
    std::uint32_t columns_{0U};
    std::uint32_t rows_{0U};
    std::vector<Cell> cells_{};
};

/// Appends the glyphs of row @p row to @p text as UTF-8, without colours and without a line end. A glyph that is
/// not a scalar value, or is a control character, is written as '?'.
/// @pre row < canvas.rows()
void append_row_glyphs(const Canvas& canvas, std::uint32_t row, std::string& text) noexcept;

}  // namespace letter

#endif  // LETTER_RENDER_CANVAS_HPP
