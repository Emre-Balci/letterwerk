#include "letter/render/canvas.hpp"

#include <cstddef>

#include "letter/limits.hpp"
#include "letter/text/utf8.hpp"
#include "takt/core/assert.hpp"

namespace letter {

takt::Status Canvas::reset(const std::uint32_t columns, const std::uint32_t rows) noexcept {
    takt::Status status{takt::Status::kOk};
    if ((columns == 0U) || (rows == 0U)) {
        status = takt::Status::kInvalidArgument;
    } else if ((columns > kMaxCanvasSide) || (rows > kMaxCanvasSide)) {
        status = takt::Status::kResourceLimit;
    }
    if (takt::is_ok(status)) {
        columns_ = columns;
        rows_ = rows;
        cells_.assign(static_cast<std::size_t>(columns) * rows, Cell{});
    } else {
        clear();
    }
    return status;
}

void Canvas::clear() noexcept {
    columns_ = 0U;
    rows_ = 0U;
    cells_ = std::vector<Cell>{};
}

const Cell& Canvas::at(const std::uint32_t column, const std::uint32_t row) const noexcept {
    TAKT_ASSERT((column < columns_) && (row < rows_));
    return cells_[(static_cast<std::size_t>(row) * columns_) + column];
}

Cell& Canvas::at(const std::uint32_t column, const std::uint32_t row) noexcept {
    TAKT_ASSERT((column < columns_) && (row < rows_));
    return cells_[(static_cast<std::size_t>(row) * columns_) + column];
}

void append_row_glyphs(const Canvas& canvas, const std::uint32_t row, std::string& text) noexcept {
    TAKT_ASSERT(row < canvas.rows());
    for (std::uint32_t column{0U}; column < canvas.columns(); ++column) {
        const char32_t glyph{canvas.at(column, row).glyph};
        // append_utf8() appends nothing for a value that is not a scalar value.
        if (is_control(glyph) || !takt::is_ok(append_utf8(glyph, text))) {
            text.push_back('?');
        }
    }
}

}  // namespace letter
