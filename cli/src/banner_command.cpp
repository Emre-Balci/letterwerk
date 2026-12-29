// The banner command: text drawn with the core's built-in bitmap font or a FIGlet font the user supplies.
#include "banner_command.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#include "letter/codec/png.hpp"
#include "letter/output/writers.hpp"
#include "letter/render/canvas.hpp"
#include "letter/render/raster.hpp"
#include "letter/text/banner.hpp"
#include "letter/text/figlet.hpp"
#include "letter/text/utf8.hpp"
#include "takt/containers/span.hpp"
#include "takt/containers/static_string.hpp"
#include "takt/core/status.hpp"
#include "takt/file/whole_file.hpp"
#include "takt/numeric/number_text.hpp"

namespace letter::cli {

namespace {

/// Room for a file name, enough for the limit of takt::write_file().
constexpr std::size_t kMaxPathBytes{4096U};
constexpr std::uint32_t kMaxSpacing{8U};

/// The parsed command line of "banner": what render_banner(), render_figlet() and a writer need.
struct BannerCommandOptions final {
    BannerOptions banner{};
    bool has_font{false};
    takt::StaticString<kMaxPathBytes> font{};
    bool html{false};
    bool png{false};
    std::uint32_t scale{1U};
    bool trim{true};
    bool has_output{false};
    takt::StaticString<kMaxPathBytes> output{};
};

[[nodiscard]] constexpr bool is_flag_option(const std::string_view name) noexcept {
    return (name == "compact") || (name == "html") || (name == "no-trim") || (name == "png");
}

[[nodiscard]] constexpr bool is_valued_option(const std::string_view name) noexcept {
    return (name == "font") || (name == "ink") || (name == "spacing") || (name == "output") || (name == "scale");
}

/// Writes the error line of a valued option whose value is missing or bad: the option's name and what it takes.
void write_value_error(const std::string_view name, const takt::CommandOutput& out) noexcept {
    out.write(std::string_view{"error: --"});
    out.write(name);
    if (name == "font") {
        out.write(std::string_view{" takes a file name"});
    } else if (name == "ink") {
        out.write(std::string_view{" takes one UTF-8 glyph, without control characters"});
    } else if (name == "spacing") {
        out.write(std::string_view{" takes a whole number from 0 to 8"});
    } else if (name == "scale") {
        out.write(std::string_view{" takes a whole number from 1 to 8"});
    } else if (name == "output") {
        out.write(std::string_view{" takes a file name"});
    } else {
        out.write(std::string_view{" takes a value"});
    }
    out.line(std::string_view{});
}

/// Checks every "--name" or "--name=value" before "--": a typo must never be ignored.
[[nodiscard]] takt::Status check_options(const takt::CommandArguments& arguments,
                                           const takt::CommandOutput& out) noexcept {
    const takt::Span<const std::string_view> tokens{arguments.tokens()};
    takt::Status status{takt::Status::kOk};
    for (std::size_t index{0U}; (index < tokens.size()) && takt::is_ok(status); ++index) {
        const std::string_view token{tokens[index]};
        if (token == std::string_view{"--"}) {
            break;
        }
        const bool option{(token.size() > 2U) && (token[0U] == '-') && (token[1U] == '-')};
        if (option) {
            const std::string_view body{token.substr(2U)};
            const std::size_t equals{body.find('=')};
            const std::string_view name{body.substr(0U, equals)};
            const bool has_value{equals != std::string_view::npos};
            if (is_flag_option(name)) {
                if (has_value) {
                    out.write(std::string_view{"error: --"});
                    out.write(name);
                    out.line(std::string_view{" takes no value"});
                    status = takt::Status::kInvalidArgument;
                }
            } else if (is_valued_option(name)) {
                if (!has_value) {
                    write_value_error(name, out);
                    status = takt::Status::kInvalidArgument;
                }
            } else {
                out.write(std::string_view{"error: unknown option --"});
                out.line(name);
                status = takt::Status::kInvalidArgument;
            }
        }
    }
    return status;
}

[[nodiscard]] takt::Status parse_ink_option(const takt::CommandArguments& arguments, char32_t& ink,
                                              const takt::CommandOutput& out) noexcept {
    const takt::Result<std::string_view> text{arguments.option("ink")};
    takt::Status status{takt::Status::kOk};
    if (!text.has_value()) {
        ink = U'#';
    } else {
        std::size_t offset{0U};
        const takt::Result<char32_t> decoded{next_code_point(text.value(), offset)};
        if (!decoded.has_value() || (offset != text.value().size())) {
            write_value_error("ink", out);
            status = takt::Status::kInvalidArgument;
        } else if (!is_scalar_value(decoded.value()) || is_control(decoded.value())) {
            write_value_error("ink", out);
            status = takt::Status::kInvalidArgument;
        } else {
            ink = decoded.value();
        }
    }
    return status;
}

[[nodiscard]] takt::Status parse_spacing_option(const takt::CommandArguments& arguments, std::uint32_t& spacing,
                                                  const takt::CommandOutput& out) noexcept {
    const takt::Result<std::string_view> text{arguments.option("spacing")};
    takt::Status status{takt::Status::kOk};
    if (!text.has_value()) {
        spacing = 1U;
    } else {
        const takt::Result<std::uint32_t> parsed{takt::parse_unsigned<std::uint32_t>(
            takt::Span<const char>{text.value().data(), text.value().size()})};
        if (!parsed.has_value() || (parsed.value() > kMaxSpacing)) {
            write_value_error("spacing", out);
            status = takt::Status::kInvalidArgument;
        } else {
            spacing = parsed.value();
        }
    }
    return status;
}

[[nodiscard]] takt::Status parse_scale_option(const takt::CommandArguments& arguments, std::uint32_t& scale,
                                                const takt::CommandOutput& out) noexcept {
    const takt::Result<std::string_view> text{arguments.option("scale")};
    takt::Status status{takt::Status::kOk};
    if (!text.has_value()) {
        scale = 1U;
    } else {
        const takt::Result<std::uint32_t> parsed{takt::parse_unsigned<std::uint32_t>(
            takt::Span<const char>{text.value().data(), text.value().size()})};
        if (!parsed.has_value() || (parsed.value() < 1U) || (parsed.value() > kMaxRasterScale)) {
            write_value_error("scale", out);
            status = takt::Status::kInvalidArgument;
        } else {
            scale = parsed.value();
        }
    }
    return status;
}

[[nodiscard]] takt::Status parse_font_option(const takt::CommandArguments& arguments, BannerCommandOptions& options,
                                               const takt::CommandOutput& out) noexcept {
    const takt::Result<std::string_view> font{arguments.option("font")};
    takt::Status status{takt::Status::kOk};
    options.has_font = font.has_value();
    if (options.has_font && (font.value().empty() || !options.font.assign(font.value()))) {
        write_value_error("font", out);
        status = takt::Status::kInvalidArgument;
    }
    return status;
}

/// @return true if the options that only the built-in font has are on the command line.
[[nodiscard]] bool has_builtin_font_option(const takt::CommandArguments& arguments) noexcept {
    return arguments.option("ink").has_value() || arguments.option("spacing").has_value() ||
           arguments.has_flag("compact");
}

[[nodiscard]] takt::Status check_option_combinations(const takt::CommandArguments& arguments,
                                                       const BannerCommandOptions& options,
                                                       const takt::CommandOutput& out) noexcept {
    takt::Status status{takt::Status::kOk};
    if (options.png && !options.has_output) {
        out.line(std::string_view{"error: --png needs --output=<file>"});
        status = takt::Status::kInvalidArgument;
    } else if (options.png && options.html) {
        out.line(std::string_view{"error: give only one of --html and --png"});
        status = takt::Status::kInvalidArgument;
    } else if (arguments.option("scale").has_value() && !options.png) {
        out.line(std::string_view{"error: --scale applies only to --png"});
        status = takt::Status::kInvalidArgument;
    }
    return status;
}

[[nodiscard]] takt::Status parse_options(const takt::CommandArguments& arguments, BannerCommandOptions& options,
                                           const takt::CommandOutput& out) noexcept {
    takt::Status status{check_options(arguments, out)};
    if (takt::is_ok(status)) {
        status = parse_font_option(arguments, options, out);
    }
    if (takt::is_ok(status) && options.has_font && has_builtin_font_option(arguments)) {
        out.line(std::string_view{"error: --ink, --spacing and --compact do not apply to --font"});
        status = takt::Status::kInvalidArgument;
    }
    if (takt::is_ok(status)) {
        status = parse_ink_option(arguments, options.banner.ink, out);
    }
    if (takt::is_ok(status)) {
        status = parse_spacing_option(arguments, options.banner.spacing, out);
    }
    if (takt::is_ok(status)) {
        status = parse_scale_option(arguments, options.scale, out);
    }
    if (takt::is_ok(status)) {
        options.banner.compact = arguments.has_flag("compact");
        options.html = arguments.has_flag("html");
        options.png = arguments.has_flag("png");
        options.trim = !arguments.has_flag("no-trim");
        const takt::Result<std::string_view> output{arguments.option("output")};
        options.has_output = output.has_value();
        if (options.has_output && (output.value().empty() || !options.output.assign(output.value()))) {
            write_value_error("output", out);
            status = takt::Status::kInvalidArgument;
        }
    }
    if (takt::is_ok(status)) {
        status = check_option_combinations(arguments, options, out);
    }
    return status;
}

void write_file_error(const std::string_view action, const std::string_view path, const takt::Status status,
                      const takt::CommandOutput& out) noexcept {
    out.write(std::string_view{"error: "});
    out.write(action);
    out.write(std::string_view{" '"});
    out.write(path);
    out.write(std::string_view{"': "});
    out.line(takt::to_string(status));
}

[[nodiscard]] takt::Status run_banner(const takt::CommandArguments& arguments,
                                        const takt::CommandOutput& out) noexcept {
    const takt::Result<std::string_view> text{arguments.positional(0U)};
    if (!text.has_value() || arguments.positional(1U).has_value()) {
        out.line(std::string_view{"error: give one text (quote it if it has spaces)"});
        return takt::Status::kInvalidArgument;
    }
    BannerCommandOptions options{};
    takt::Status status{parse_options(arguments, options, out)};
    if (!takt::is_ok(status)) {
        return status;
    }
    Canvas canvas{};
    if (options.has_font) {
        FigletFont font{};
        status = font.load_file(options.font.c_str());
        if (!takt::is_ok(status)) {
            write_file_error("cannot read the font", options.font.view(), status, out);
            return status;
        }
        status = render_figlet(font, text.value(), canvas);
    } else {
        status = render_banner(text.value(), options.banner, canvas);
    }
    if (!takt::is_ok(status)) {
        out.write(std::string_view{"error: cannot draw the banner: "});
        out.line(takt::to_string(status));
        return status;
    }
    if (options.png) {
        RasterOptions raster_options{};
        raster_options.scale = options.scale;
        raster_options.color = false;
        Image image{};
        status = rasterize(canvas, raster_options, image);
        if (takt::is_ok(status)) {
            status = save_png(options.output.c_str(), image);
        }
        if (!takt::is_ok(status)) {
            write_file_error("cannot write", options.output.view(), status, out);
            return status;
        }
        return takt::Status::kOk;
    }
    std::string result{};
    if (options.html) {
        write_html(canvas, false, result);
    } else {
        TextOptions text_options{};
        text_options.color = ColorMode::kNone;
        text_options.trim = options.trim;
        write_text(canvas, text_options, result);
    }
    if (options.has_output) {
        const takt::Span<const std::uint8_t> bytes{reinterpret_cast<const std::uint8_t*>(result.data()),
                                                     result.size()};
        status = takt::write_file(options.output.c_str(), bytes, 0x1A4U);
        if (!takt::is_ok(status)) {
            write_file_error("cannot write", options.output.view(), status, out);
            return status;
        }
    } else {
        out.write(result);
    }
    return takt::Status::kOk;
}

constexpr std::string_view kBannerUsage{
    "<text> [--font=<file>] [--ink=<glyph>] [--spacing=<n>] [--compact] [--html] [--output=<file>] [--no-trim]\n"
    "  [--png] [--scale=<n>]"};

}  // namespace

takt::Status add_banner_commands(takt::CommandRegistry& registry) noexcept {
    return registry.add("banner", "Draws text with the built-in 5x7 font or a FIGlet font", kBannerUsage, &run_banner);
}

}  // namespace letter::cli
