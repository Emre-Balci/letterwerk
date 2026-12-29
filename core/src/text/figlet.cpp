// The FIGlet font loader and full-width banners, as letter/text/figlet.hpp specifies.
#include "letter/text/figlet.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "letter/limits.hpp"
#include "letter/text/utf8.hpp"
#include "takt/core/status.hpp"
#include "takt/file/file.hpp"
#include "takt/file/whole_file.hpp"
#include "takt/numeric/integer.hpp"

namespace letter {
namespace {

constexpr std::string_view kHeaderSignature{"flf2a"};
constexpr std::size_t kHeaderSignatureLength{5U};
constexpr std::uint32_t kFirstRequiredCodePoint{0x20U};
constexpr std::size_t kRequiredGlyphCount{95U};
constexpr std::array<char32_t, 7U> kGermanCodePoints{
    char32_t{0xC4U}, char32_t{0xD6U}, char32_t{0xDCU}, char32_t{0xE4U},
    char32_t{0xF6U}, char32_t{0xFCU}, char32_t{0xDFU}};
constexpr char32_t kSpace{U' '};
constexpr char32_t kQuestionMark{U'?'};
constexpr Rgb kWhiteForeground{255U, 255U, 255U};

/// Reads the lines of @p text, one at a time, dropping a trailing '\r' from each.
class LineReader final {
public:
    explicit LineReader(const std::string_view text) noexcept : text_{text} {}

    [[nodiscard]] bool next(std::string_view& line) noexcept {
        bool has_line{offset_ < text_.size()};
        if (has_line) {
            const std::size_t newline{text_.find('\n', offset_)};
            const std::size_t start{offset_};
            const std::size_t end{(newline == std::string_view::npos) ? text_.size() : newline};
            offset_ = (newline == std::string_view::npos) ? text_.size() : newline + 1U;
            std::size_t content_end{end};
            if ((content_end > start) && (text_[content_end - 1U] == '\r')) {
                --content_end;
            }
            line = text_.substr(start, content_end - start);
        }
        return has_line;
    }

    /// Consumes empty lines, leaving the next non-empty line unread.
    void skip_blank_lines() noexcept {
        bool skipping{true};
        while (skipping && (offset_ < text_.size())) {
            const std::size_t before{offset_};
            std::string_view line{};
            if (next(line) && line.empty()) {
                continue;
            }
            offset_ = before;
            skipping = false;
        }
    }

    [[nodiscard]] bool has_more() const noexcept {
        return offset_ < text_.size();
    }

private:
    std::string_view text_;
    std::size_t offset_{0U};
};

struct Header final {
    char32_t hardblank{U'$'};
    std::uint32_t height{0U};
    std::uint32_t comment_lines{0U};
};

struct CodeTag final {
    char32_t code_point{0U};
    bool skip{false};
};

struct Layout final {
    std::uint64_t width{0U};
    std::uint64_t lines{1U};
};

[[nodiscard]] std::uint32_t digit_value(const char character) noexcept {
    std::uint32_t value{16U};
    if ((character >= '0') && (character <= '9')) {
        value = static_cast<std::uint32_t>(character - '0');
    } else if ((character >= 'a') && (character <= 'f')) {
        value = static_cast<std::uint32_t>(character - 'a') + 10U;
    } else if ((character >= 'A') && (character <= 'F')) {
        value = static_cast<std::uint32_t>(character - 'A') + 10U;
    }
    return value;
}

/// Reads the digits of @p text at @p offset in @p base, saturating at UINT64_MAX.
/// @return true if at least one digit was read.
[[nodiscard]] bool parse_unsigned(std::string_view text, std::size_t& offset, const std::uint32_t base,
                                  std::uint64_t& value) noexcept {
    value = 0U;
    bool any_digit{false};
    bool overflow{false};
    while (offset < text.size()) {
        const std::uint32_t digit{digit_value(text[offset])};
        if (digit >= base) {
            break;
        }
        any_digit = true;
        if (!overflow) {
            const std::uint64_t maximum{std::numeric_limits<std::uint64_t>::max()};
            if (value > ((maximum - digit) / base)) {
                overflow = true;
                value = maximum;
            } else {
                value = (value * base) + digit;
            }
        }
        ++offset;
    }
    return any_digit;
}

/// Reads a decimal number with an optional leading '-', saturating at the int64 limits.
/// @return true if at least one digit was read.
[[nodiscard]] bool parse_decimal(const std::string_view text, std::size_t& offset, std::int64_t& value) noexcept {
    bool negative{false};
    if ((offset < text.size()) && (text[offset] == '-')) {
        negative = true;
        ++offset;
    }
    std::uint64_t magnitude{0U};
    const bool any_digit{parse_unsigned(text, offset, 10U, magnitude)};
    if (any_digit) {
        const std::uint64_t maximum_positive{static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())};
        if (negative) {
            if (magnitude >= (maximum_positive + 1U)) {
                value = std::numeric_limits<std::int64_t>::min();
            } else {
                value = -static_cast<std::int64_t>(magnitude);
            }
        } else if (magnitude > maximum_positive) {
            value = std::numeric_limits<std::int64_t>::max();
        } else {
            value = static_cast<std::int64_t>(magnitude);
        }
    }
    return any_digit;
}

/// Reads one header number, which must follow at least one space.
[[nodiscard]] bool parse_header_number(const std::string_view line, std::size_t& offset,
                                       std::int64_t& value) noexcept {
    bool separated{false};
    while ((offset < line.size()) && (line[offset] == ' ')) {
        separated = true;
        ++offset;
    }
    return separated && parse_decimal(line, offset, value);
}

[[nodiscard]] takt::Status parse_header(const std::string_view line, Header& header) noexcept {
    takt::Status status{takt::Status::kInvalidArgument};
    if (line.substr(0U, kHeaderSignatureLength) == kHeaderSignature) {
        std::size_t offset{kHeaderSignatureLength};
        const takt::Result<char32_t> hardblank{next_code_point(line, offset)};
        std::int64_t height{0};
        std::int64_t baseline{0};
        std::int64_t max_length{0};
        std::int64_t old_layout{0};
        std::int64_t comment_lines{0};
        const bool numbers_read{parse_header_number(line, offset, height) &&
                                parse_header_number(line, offset, baseline) &&
                                parse_header_number(line, offset, max_length) &&
                                parse_header_number(line, offset, old_layout) &&
                                parse_header_number(line, offset, comment_lines)};
        if (hardblank.has_value() && (hardblank.value() != kSpace) && (hardblank.value() != U'\r') &&
            (hardblank.value() != U'\n') && numbers_read && (height >= 1) &&
            (height <= static_cast<std::int64_t>(kMaxFigletHeight)) && (baseline >= 1) && (baseline <= height) &&
            (comment_lines >= 0) && (comment_lines <= static_cast<std::int64_t>(kMaxFigletFileBytes))) {
            header.hardblank = hardblank.value();
            header.height = static_cast<std::uint32_t>(height);
            header.comment_lines = static_cast<std::uint32_t>(comment_lines);
            status = takt::Status::kOk;
        }
    }
    return status;
}

/// Reads one glyph line: removes its end mark and the equal code points before it, then turns every hardblank
/// into a space. @return kInvalidArgument for an empty line, malformed UTF-8 or more than kMaxFigletWidth code
/// points after removing the end mark.
[[nodiscard]] takt::Status read_row(const std::string_view line, const char32_t hardblank,
                                      std::u32string& row) noexcept {
    takt::Status status{takt::Status::kOk};
    std::size_t offset{0U};
    std::size_t position{0U};
    std::size_t content_length{0U};
    char32_t last{0U};
    bool has_code_point{false};
    while (takt::is_ok(status) && (offset < line.size())) {
        const takt::Result<char32_t> code_point{next_code_point(line, offset)};
        if (!code_point.has_value()) {
            status = takt::Status::kInvalidArgument;
        } else {
            if (!has_code_point || (code_point.value() != last)) {
                last = code_point.value();
                content_length = position;
                has_code_point = true;
            }
            ++position;
        }
    }
    if (takt::is_ok(status) && !has_code_point) {
        status = takt::Status::kInvalidArgument;
    }
    if (takt::is_ok(status) && (content_length > static_cast<std::size_t>(kMaxFigletWidth))) {
        status = takt::Status::kInvalidArgument;
    }
    if (takt::is_ok(status)) {
        row.clear();
        row.reserve(content_length);
        offset = 0U;
        for (std::size_t index{0U}; takt::is_ok(status) && (index < content_length); ++index) {
            const takt::Result<char32_t> code_point{next_code_point(line, offset)};
            if (!code_point.has_value()) {
                status = takt::Status::kInvalidArgument;
            } else {
                row.push_back((code_point.value() == hardblank) ? kSpace : code_point.value());
            }
        }
    }
    return status;
}

[[nodiscard]] takt::Status read_glyph(LineReader& reader, const Header& header, const char32_t code_point,
                                        FigletGlyph& glyph) noexcept {
    takt::Status status{takt::Status::kOk};
    glyph.code_point = code_point;
    glyph.rows.clear();
    glyph.rows.reserve(header.height);
    std::size_t longest_row{0U};
    for (std::uint32_t index{0U}; takt::is_ok(status) && (index < header.height); ++index) {
        std::string_view line{};
        if (!reader.next(line)) {
            status = takt::Status::kInvalidArgument;
        } else {
            std::u32string row{};
            status = read_row(line, header.hardblank, row);
            if (takt::is_ok(status)) {
                if (row.size() > longest_row) {
                    longest_row = row.size();
                }
                glyph.rows.push_back(std::move(row));
            }
        }
    }
    if (takt::is_ok(status)) {
        for (std::u32string& row : glyph.rows) {
            row.append(longest_row - row.size(), kSpace);
        }
    }
    return status;
}

[[nodiscard]] takt::Status read_and_add_glyph(LineReader& reader, const Header& header,
                                                const char32_t code_point,
                                                std::vector<FigletGlyph>& glyphs) noexcept {
    FigletGlyph glyph{};
    const takt::Status status{read_glyph(reader, header, code_point, glyph)};
    if (takt::is_ok(status)) {
        glyphs.push_back(std::move(glyph));
    }
    return status;
}

[[nodiscard]] takt::Status read_required_glyphs(LineReader& reader, const Header& header,
                                                  std::vector<FigletGlyph>& glyphs) noexcept {
    takt::Status status{takt::Status::kOk};
    for (std::size_t index{0U}; takt::is_ok(status) && (index < kRequiredGlyphCount); ++index) {
        const char32_t code_point{static_cast<char32_t>(kFirstRequiredCodePoint + index)};
        status = read_and_add_glyph(reader, header, code_point, glyphs);
    }
    return status;
}

[[nodiscard]] takt::Status read_german_glyphs(LineReader& reader, const Header& header,
                                                std::vector<FigletGlyph>& glyphs) noexcept {
    takt::Status status{takt::Status::kOk};
    for (std::size_t index{0U}; takt::is_ok(status) && (index < kGermanCodePoints.size()); ++index) {
        status = read_and_add_glyph(reader, header, kGermanCodePoints[index], glyphs);
    }
    return status;
}

[[nodiscard]] bool has_code_point(const std::vector<FigletGlyph>& glyphs, const char32_t code_point) noexcept {
    bool found{false};
    for (std::size_t index{0U}; !found && (index < glyphs.size()); ++index) {
        found = glyphs[index].code_point == code_point;
    }
    return found;
}

/// Parses a code tag at the start of @p line: decimal, "0x" hexadecimal or leading-"0" octal, optionally negative.
[[nodiscard]] bool parse_code_tag(const std::string_view line, CodeTag& tag) noexcept {
    std::size_t offset{0U};
    bool negative{false};
    if ((offset < line.size()) && (line[offset] == '-')) {
        negative = true;
        ++offset;
    }
    std::uint32_t base{10U};
    if (((offset + 1U) < line.size()) && (line[offset] == '0') &&
        ((line[offset + 1U] == 'x') || (line[offset + 1U] == 'X'))) {
        base = 16U;
        offset += 2U;
    } else if ((offset < line.size()) && (line[offset] == '0')) {
        base = 8U;
    }
    std::uint64_t value{0U};
    const bool any_digit{parse_unsigned(line, offset, base, value)};
    const bool followed{(offset == line.size()) || (line[offset] == ' ') || (line[offset] == '\t')};
    const bool valid{any_digit && followed};
    if (valid) {
        tag.skip = negative || (value > static_cast<std::uint64_t>(kMaxCodePoint));
        tag.code_point = tag.skip ? char32_t{0U} : static_cast<char32_t>(value);
    }
    return valid;
}

[[nodiscard]] takt::Status read_tagged_glyphs(LineReader& reader, const Header& header,
                                                std::vector<FigletGlyph>& glyphs) noexcept {
    reader.skip_blank_lines();
    takt::Status status{takt::Status::kOk};
    while (takt::is_ok(status) && reader.has_more()) {
        std::string_view line{};
        if (!reader.next(line)) {
            status = takt::Status::kInvalidArgument;
        } else {
            CodeTag tag{};
            if (!parse_code_tag(line, tag)) {
                status = takt::Status::kInvalidArgument;
            } else {
                FigletGlyph glyph{};
                status = read_glyph(reader, header, tag.code_point, glyph);
                if (takt::is_ok(status) && !tag.skip && !has_code_point(glyphs, glyph.code_point)) {
                    if (glyphs.size() >= kMaxFigletGlyphs) {
                        status = takt::Status::kResourceLimit;
                    } else {
                        glyphs.push_back(std::move(glyph));
                    }
                }
            }
        }
        if (takt::is_ok(status)) {
            reader.skip_blank_lines();
        }
    }
    return status;
}

[[nodiscard]] const FigletGlyph* glyph_for(const FigletFont& font, const char32_t code_point) noexcept {
    const FigletGlyph* glyph{font.find(code_point)};
    if (glyph == nullptr) {
        glyph = font.find(kQuestionMark);
    }
    return glyph;
}

[[nodiscard]] std::uint32_t glyph_columns(const FigletGlyph& glyph) noexcept {
    return glyph.rows.empty() ? 0U : takt::saturating_narrow<std::uint32_t>(glyph.rows[0U].size());
}

[[nodiscard]] takt::Status measure_text(const FigletFont& font, const std::string_view text,
                                          Layout& layout) noexcept {
    takt::Status status{takt::Status::kOk};
    std::size_t offset{0U};
    std::uint64_t line_width{0U};
    std::uint64_t widest_line{0U};
    std::uint64_t lines{1U};
    while (takt::is_ok(status) && (offset < text.size())) {
        const takt::Result<char32_t> code_point{next_code_point(text, offset)};
        if (!code_point.has_value()) {
            status = takt::Status::kInvalidArgument;
        } else if (code_point.value() == U'\n') {
            if (offset < text.size()) {
                ++lines;
            }
            if (line_width > widest_line) {
                widest_line = line_width;
            }
            line_width = 0U;
        } else if (is_control(code_point.value())) {
            status = takt::Status::kInvalidArgument;
        } else {
            const FigletGlyph* glyph{glyph_for(font, code_point.value())};
            if (glyph != nullptr) {
                line_width += glyph_columns(*glyph);
            }
            if (line_width > static_cast<std::uint64_t>(kMaxCanvasSide)) {
                status = takt::Status::kResourceLimit;
            }
        }
    }
    if (takt::is_ok(status)) {
        if (line_width > widest_line) {
            widest_line = line_width;
        }
        layout.width = widest_line;
        layout.lines = lines;
    }
    return status;
}

void draw_glyph(Canvas& canvas, const FigletGlyph& glyph, const std::uint32_t first_row,
                const std::uint32_t first_column) noexcept {
    for (std::size_t row_index{0U}; row_index < glyph.rows.size(); ++row_index) {
        const std::u32string& row{glyph.rows[row_index]};
        const std::uint32_t target_row{first_row + static_cast<std::uint32_t>(row_index)};
        for (std::size_t column_index{0U}; column_index < row.size(); ++column_index) {
            const char32_t code_point{row[column_index]};
            const std::uint32_t target_column{first_column + static_cast<std::uint32_t>(column_index)};
            canvas.at(target_column, target_row) =
                (code_point == kSpace) ? Cell{} : Cell{code_point, kWhiteForeground, Rgb{}, false};
        }
    }
}

}  // namespace

takt::Status FigletFont::load(const std::string_view text) noexcept {
    height_ = 0U;
    glyphs_.clear();
    if (text.empty()) {
        return takt::Status::kInvalidArgument;
    }
    if (text.size() > kMaxFigletFileBytes) {
        return takt::Status::kResourceLimit;
    }
    if (!code_point_count(text).has_value()) {
        return takt::Status::kInvalidArgument;
    }

    LineReader reader{text};
    std::string_view line{};
    Header header{};
    takt::Status status{takt::Status::kInvalidArgument};
    if (reader.next(line)) {
        status = parse_header(line, header);
    }
    for (std::uint32_t index{0U}; takt::is_ok(status) && (index < header.comment_lines); ++index) {
        if (!reader.next(line)) {
            status = takt::Status::kInvalidArgument;
        }
    }
    std::vector<FigletGlyph> glyphs{};
    if (takt::is_ok(status)) {
        glyphs.reserve(kRequiredGlyphCount + kGermanCodePoints.size());
        status = read_required_glyphs(reader, header, glyphs);
    }
    if (takt::is_ok(status)) {
        reader.skip_blank_lines();
        if (reader.has_more()) {
            status = read_german_glyphs(reader, header, glyphs);
            if (takt::is_ok(status)) {
                status = read_tagged_glyphs(reader, header, glyphs);
            }
        }
    }
    if (takt::is_ok(status)) {
        height_ = header.height;
        glyphs_ = std::move(glyphs);
    }
    return status;
}

takt::Status FigletFont::load_file(const char* const path) noexcept {
    height_ = 0U;
    glyphs_.clear();
    if (path == nullptr) {
        return takt::Status::kInvalidArgument;
    }
    const takt::Result<std::uint64_t> size{takt::file_size(path)};
    if (!size.has_value()) {
        return size.status();
    }
    if (size.value() == 0U) {
        return takt::Status::kInvalidArgument;
    }
    if (size.value() > static_cast<std::uint64_t>(kMaxFigletFileBytes)) {
        return takt::Status::kResourceLimit;
    }
    std::vector<std::uint8_t> data(static_cast<std::size_t>(size.value()));
    const takt::Result<std::size_t> read{
        takt::read_file(path, takt::Span<std::uint8_t>{data.data(), data.size()})};
    if (!read.has_value()) {
        return read.status();
    }
    if (read.value() == 0U) {
        return takt::Status::kInvalidArgument;
    }
    const std::string_view text{reinterpret_cast<const char*>(data.data()), read.value()};
    return load(text);
}

const FigletGlyph* FigletFont::find(const char32_t code_point) const noexcept {
    const FigletGlyph* found{nullptr};
    for (const FigletGlyph& glyph : glyphs_) {
        if ((found == nullptr) && (glyph.code_point == code_point)) {
            found = &glyph;
        }
    }
    return found;
}

takt::Status render_figlet(const FigletFont& font, const std::string_view text, Canvas& canvas) noexcept {
    canvas.clear();
    if (font.empty() || text.empty()) {
        return takt::Status::kInvalidArgument;
    }
    Layout layout{};
    takt::Status status{measure_text(font, text, layout)};
    if (!takt::is_ok(status)) {
        return status;
    }
    const std::uint64_t rows{static_cast<std::uint64_t>(font.height()) * layout.lines};
    if ((layout.width > static_cast<std::uint64_t>(kMaxCanvasSide)) ||
        (rows > static_cast<std::uint64_t>(kMaxCanvasSide))) {
        return takt::Status::kResourceLimit;
    }
    const std::uint32_t columns{static_cast<std::uint32_t>((layout.width == 0U) ? 1U : layout.width)};
    status = canvas.reset(columns, static_cast<std::uint32_t>(rows));
    if (!takt::is_ok(status)) {
        return status;
    }
    std::uint32_t line_index{0U};
    std::uint32_t column{0U};
    std::size_t offset{0U};
    while (offset < text.size()) {
        const takt::Result<char32_t> code_point{next_code_point(text, offset)};
        if (!code_point.has_value()) {
            canvas.clear();
            return takt::Status::kInvalidArgument;
        }
        if (code_point.value() == U'\n') {
            if (offset < text.size()) {
                ++line_index;
            }
            column = 0U;
        } else {
            const FigletGlyph* glyph{glyph_for(font, code_point.value())};
            if (glyph != nullptr) {
                draw_glyph(canvas, *glyph, line_index * font.height(), column);
                column += glyph_columns(*glyph);
            }
        }
    }
    return takt::Status::kOk;
}

}  // namespace letter
