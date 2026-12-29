// The image and ramps commands: the tool's options over letter-core.
#include "image_command.hpp"

#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

#include "letter/app/animation.hpp"
#include "letter/app/convert.hpp"
#include "letter/app/names.hpp"
#include "letter/codec/png.hpp"
#include "letter/image/image.hpp"
#include "letter/limits.hpp"
#include "letter/output/writers.hpp"
#include "letter/render/canvas.hpp"
#include "letter/render/ramp.hpp"
#include "letter/render/raster.hpp"
#include "takt/containers/span.hpp"
#include "takt/containers/static_string.hpp"
#include "takt/core/status.hpp"
#include "takt/file/whole_file.hpp"
#include "takt/numeric/number_text.hpp"
#include "takt/protocol/text.hpp"
#include "takt/time/clock.hpp"

namespace letter::cli {

namespace {

/// Room for a file name, enough for the limit of takt::write_file().
constexpr std::size_t kMaxPathBytes{4096U};

/// The largest number of times --animate shows the frames; 0 repeats them until Ctrl+C.
constexpr std::uint32_t kMaxAnimationLoops{1000U};

/// The parsed command line of "image": what convert() and a writer need.
struct ImageOptions final {
    ConvertOptions convert{};
    TextOptions text{};
    bool html{false};
    bool png{false};
    std::uint32_t scale{1U};
    bool animate{false};
    std::uint32_t loops{1U};
    bool has_output{false};
    takt::StaticString<kMaxPathBytes> output{};
};

[[nodiscard]] constexpr bool is_flag_option(const std::string_view name) noexcept {
    return (name == "invert") || (name == "no-fill") || (name == "mono") || (name == "html") ||
           (name == "no-trim") || (name == "png") || (name == "animate");
}

[[nodiscard]] constexpr bool is_valued_option(const std::string_view name) noexcept {
    return (name == "columns") || (name == "rows") || (name == "aspect") || (name == "mode") ||
           (name == "ramp") || (name == "glyphs") || (name == "dither") || (name == "levels") ||
           (name == "contrast") || (name == "brightness") || (name == "gamma") || (name == "edge-threshold") ||
           (name == "color") || (name == "output") || (name == "scale") || (name == "loop");
}

template <typename E, std::size_t N>
void write_table_names(const std::array<NamedValue<E>, N>& table, const takt::CommandOutput& out) noexcept {
    for (std::size_t index{0U}; index < N; ++index) {
        if (index != 0U) {
            out.write(std::string_view{", "});
        }
        out.write(table[index].name);
    }
}

/// Writes the error line of a valued option whose value is missing or bad: the option's name and what it takes.
void write_value_error(const std::string_view name, const takt::CommandOutput& out) noexcept {
    out.write(std::string_view{"error: --"});
    out.write(name);
    if (name == "mode") {
        out.write(std::string_view{" takes one of: "});
        write_table_names(kModeNames, out);
    } else if (name == "dither") {
        out.write(std::string_view{" takes one of: "});
        write_table_names(kDitherNames, out);
    } else if (name == "levels") {
        out.write(std::string_view{" takes one of: "});
        write_table_names(kLevelsNames, out);
    } else if (name == "color") {
        out.write(std::string_view{" takes one of: "});
        write_table_names(kColorModeNames, out);
    } else if (name == "ramp") {
        out.write(std::string_view{" takes one of: "});
        for (std::size_t index{0U}; index < kRamps.size(); ++index) {
            if (index != 0U) {
                out.write(std::string_view{", "});
            }
            out.write(kRamps[index].name);
        }
    } else if (name == "columns") {
        out.write(std::string_view{" takes a whole number from 1 to 1024"});
    } else if (name == "rows") {
        out.write(std::string_view{" takes a whole number from 0 to 1024"});
    } else if (name == "scale") {
        out.write(std::string_view{" takes a whole number from 1 to 8"});
    } else if (name == "loop") {
        out.write(std::string_view{" takes a whole number from 0 to 1000 (0: until Ctrl+C)"});
    } else if (name == "aspect") {
        out.write(std::string_view{" takes a number from 0.1 to 10"});
    } else if (name == "contrast") {
        out.write(std::string_view{" takes a number from 0 to 10"});
    } else if (name == "brightness") {
        out.write(std::string_view{" takes a number from -1 to 1"});
    } else if (name == "gamma") {
        out.write(std::string_view{" takes a number from 0.1 to 10"});
    } else if (name == "edge-threshold") {
        out.write(std::string_view{" takes a number above 0 and up to 1.5"});
    } else if (name == "glyphs") {
        out.write(std::string_view{" takes UTF-8 text of 2 to 256 glyphs, without control characters"});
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

[[nodiscard]] takt::Status parse_count_option(const takt::CommandArguments& arguments,
                                                const std::string_view name, const std::uint32_t minimum,
                                                const std::uint32_t maximum, const std::uint32_t fallback,
                                                std::uint32_t& value, const takt::CommandOutput& out) noexcept {
    const takt::Result<std::string_view> text{arguments.option(name)};
    takt::Status status{takt::Status::kOk};
    if (!text.has_value()) {
        value = fallback;
    } else {
        const takt::Result<std::uint32_t> parsed{takt::parse_unsigned<std::uint32_t>(
            takt::Span<const char>{text.value().data(), text.value().size()})};
        if (!parsed.has_value() || (parsed.value() < minimum) || (parsed.value() > maximum)) {
            write_value_error(name, out);
            status = takt::Status::kInvalidArgument;
        } else {
            value = parsed.value();
        }
    }
    return status;
}

[[nodiscard]] takt::Status parse_float_option(const takt::CommandArguments& arguments,
                                                const std::string_view name, const double minimum,
                                                const double maximum, const bool minimum_is_exclusive,
                                                const float fallback, float& value,
                                                const takt::CommandOutput& out) noexcept {
    const takt::Result<std::string_view> text{arguments.option(name)};
    takt::Status status{takt::Status::kOk};
    if (!text.has_value()) {
        value = fallback;
    } else {
        double parsed{0.0};
        const takt::Status parsed_status{
            takt::parse_number(takt::Span<const char>{text.value().data(), text.value().size()}, parsed)};
        const bool below{(minimum_is_exclusive ? !(parsed > minimum) : (parsed < minimum))};
        if (!takt::is_ok(parsed_status) || !std::isfinite(parsed) || below || (parsed > maximum)) {
            write_value_error(name, out);
            status = takt::Status::kInvalidArgument;
        } else {
            value = static_cast<float>(parsed);
        }
    }
    return status;
}

template <typename E, std::size_t N>
[[nodiscard]] takt::Status parse_named_option(const takt::CommandArguments& arguments,
                                                const std::string_view name,
                                                const std::array<NamedValue<E>, N>& table, const E fallback,
                                                E& value, const takt::CommandOutput& out) noexcept {
    const takt::Result<std::string_view> text{arguments.option(name)};
    takt::Status status{takt::Status::kOk};
    if (!text.has_value()) {
        value = fallback;
    } else {
        const takt::Result<E> found{find_value(table, text.value())};
        if (!found.has_value()) {
            write_value_error(name, out);
            status = takt::Status::kInvalidArgument;
        } else {
            value = found.value();
        }
    }
    return status;
}

[[nodiscard]] takt::Status parse_ramp_option(const takt::CommandArguments& arguments, Ramp& ramp,
                                               const takt::CommandOutput& out) noexcept {
    const takt::Result<std::string_view> named{arguments.option("ramp")};
    const takt::Result<std::string_view> glyphs{arguments.option("glyphs")};
    takt::Status status{takt::Status::kOk};
    if (named.has_value() && glyphs.has_value()) {
        out.line(std::string_view{"error: give only one of --ramp and --glyphs"});
        status = takt::Status::kInvalidArgument;
    } else if (glyphs.has_value()) {
        if (!takt::is_ok(ramp.assign(glyphs.value()))) {
            write_value_error("glyphs", out);
            status = takt::Status::kInvalidArgument;
        }
    } else if (named.has_value()) {
        const takt::Result<std::string_view> found{find_ramp(named.value())};
        if (!found.has_value() || !takt::is_ok(ramp.assign(found.value()))) {
            write_value_error("ramp", out);
            status = takt::Status::kInvalidArgument;
        }
    } else {
        // The default Ramp is the standard ramp.
    }
    return status;
}

[[nodiscard]] takt::Status parse_render_options(const takt::CommandArguments& arguments,
                                                  ConvertOptions& options,
                                                  const takt::CommandOutput& out) noexcept {
    takt::Status status{parse_count_option(arguments, "columns", 1U, kMaxCanvasSide, 80U, options.columns, out)};
    if (takt::is_ok(status)) {
        status = parse_count_option(arguments, "rows", 0U, kMaxCanvasSide, 0U, options.rows, out);
    }
    if (takt::is_ok(status)) {
        status = parse_float_option(arguments, "aspect", 0.1, 10.0, false, 0.5F, options.cell_aspect, out);
    }
    if (takt::is_ok(status)) {
        status = parse_named_option(arguments, "mode", kModeNames, Mode::kRamp, options.mode, out);
    }
    if (takt::is_ok(status)) {
        status = parse_ramp_option(arguments, options.ramp, out);
    }
    if (takt::is_ok(status)) {
        status = parse_named_option(arguments, "dither", kDitherNames, Dither::kNone, options.dither, out);
    }
    if (takt::is_ok(status)) {
        status = parse_float_option(arguments, "edge-threshold", 0.0, 1.5, true, 0.25F, options.edge_threshold,
                                    out);
    }
    if (takt::is_ok(status)) {
        options.edge_fill = !arguments.has_flag("no-fill");
    }
    return status;
}

[[nodiscard]] takt::Status parse_adjustment_options(const takt::CommandArguments& arguments,
                                                      Adjustments& adjustments,
                                                      const takt::CommandOutput& out) noexcept {
    takt::Status status{
        parse_named_option(arguments, "levels", kLevelsNames, Levels::kKeep, adjustments.levels, out)};
    if (takt::is_ok(status)) {
        status = parse_float_option(arguments, "contrast", 0.0, 10.0, false, 1.0F, adjustments.contrast, out);
    }
    if (takt::is_ok(status)) {
        status =
            parse_float_option(arguments, "brightness", -1.0, 1.0, false, 0.0F, adjustments.brightness, out);
    }
    if (takt::is_ok(status)) {
        status = parse_float_option(arguments, "gamma", 0.1, 10.0, false, 1.0F, adjustments.gamma, out);
    }
    if (takt::is_ok(status)) {
        adjustments.invert = arguments.has_flag("invert");
    }
    return status;
}

[[nodiscard]] takt::Status parse_text_options(const takt::CommandArguments& arguments, ImageOptions& options,
                                                const takt::CommandOutput& out) noexcept {
    takt::Status status{
        parse_named_option(arguments, "color", kColorModeNames, ColorMode::kNone, options.text.color, out)};
    if (takt::is_ok(status)) {
        options.text.trim = !arguments.has_flag("no-trim");
        options.html = arguments.has_flag("html");
        options.convert.block_color =
            (options.text.color != ColorMode::kNone) && !arguments.has_flag("mono");
        const takt::Result<std::string_view> output{arguments.option("output")};
        options.has_output = output.has_value();
        if (options.has_output && (output.value().empty() || !options.output.assign(output.value()))) {
            write_value_error("output", out);
            status = takt::Status::kInvalidArgument;
        }
    }
    return status;
}

[[nodiscard]] takt::Status parse_export_options(const takt::CommandArguments& arguments,
                                                  ImageOptions& options,
                                                  const takt::CommandOutput& out) noexcept {
    takt::Status status{parse_count_option(arguments, "scale", 1U, kMaxRasterScale, 1U, options.scale, out)};
    if (takt::is_ok(status)) {
        status = parse_count_option(arguments, "loop", 0U, kMaxAnimationLoops, 1U, options.loops, out);
    }
    if (takt::is_ok(status)) {
        options.png = arguments.has_flag("png");
        options.animate = arguments.has_flag("animate");
    }
    return status;
}

[[nodiscard]] takt::Status check_option_combinations(const takt::CommandArguments& arguments,
                                                       const ImageOptions& options,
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
    } else if (options.animate && (options.html || options.png || options.has_output)) {
        out.line(std::string_view{"error: --animate writes to the terminal only, not with --html, --png or "
                                  "--output"});
        status = takt::Status::kInvalidArgument;
    } else if (arguments.option("loop").has_value() && !options.animate) {
        out.line(std::string_view{"error: --loop applies only to --animate"});
        status = takt::Status::kInvalidArgument;
    }
    return status;
}

[[nodiscard]] takt::Status parse_options(const takt::CommandArguments& arguments, ImageOptions& options,
                                           const takt::CommandOutput& out) noexcept {
    takt::Status status{check_options(arguments, out)};
    if (takt::is_ok(status)) {
        status = parse_render_options(arguments, options.convert, out);
    }
    if (takt::is_ok(status)) {
        status = parse_adjustment_options(arguments, options.convert.adjustments, out);
    }
    if (takt::is_ok(status)) {
        status = parse_text_options(arguments, options, out);
    }
    if (takt::is_ok(status)) {
        status = parse_export_options(arguments, options, out);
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

/// Shows every frame of an animation in the terminal: clear the screen once, then for each frame put the cursor at
/// the top left, write the art and wait for the frame's playback delay. The frames' art is made one frame at a
/// time, so a long animation does not keep all of it in memory.
[[nodiscard]] takt::Status show_animation(const takt::StaticString<kMaxPathBytes>& path,
                                            const ImageOptions& options,
                                            const takt::CommandOutput& out) noexcept {
    std::vector<AnimationFrame> frames{};
    takt::Status status{load_animation(path.c_str(), frames)};
    if (!takt::is_ok(status)) {
        write_file_error("cannot read", path.view(), status, out);
        return status;
    }
    out.write(std::string_view{"\x1b[2J"});
    const std::uint64_t repetitions{(options.loops == 0U) ? std::numeric_limits<std::uint64_t>::max()
                                                          : static_cast<std::uint64_t>(options.loops)};
    // Bounded: a 64-bit counter, so --loop=0 (until Ctrl+C) ends at its maximum at the latest.
    for (std::uint64_t shown{0U}; shown < repetitions; ++shown) {
        for (const AnimationFrame& frame : frames) {
            out.write(std::string_view{"\x1b[H"});
            Canvas canvas{};
            status = convert(frame.image, options.convert, canvas);
            if (!takt::is_ok(status)) {
                out.write(std::string_view{"error: cannot convert the picture: "});
                out.line(takt::to_string(status));
                return status;
            }
            std::string text{};
            write_text(canvas, options.text, text);
            out.write(text);
            std::fflush(stdout);
            static_cast<void>(takt::sleep_for(std::chrono::milliseconds{playback_delay_ms(frame.delay_ms)}));
        }
    }
    return takt::Status::kOk;
}

[[nodiscard]] takt::Status run_image(const takt::CommandArguments& arguments,
                                       const takt::CommandOutput& out) noexcept {
    const takt::Result<std::string_view> file{arguments.positional(0U)};
    if (!file.has_value() || arguments.positional(1U).has_value()) {
        out.line(std::string_view{"error: give one picture file"});
        return takt::Status::kInvalidArgument;
    }
    ImageOptions options{};
    takt::Status status{parse_options(arguments, options, out)};
    if (!takt::is_ok(status)) {
        return status;
    }
    takt::StaticString<kMaxPathBytes> path{};
    if (!path.assign(file.value())) {
        out.line(std::string_view{"error: the picture file name is too long"});
        return takt::Status::kInvalidArgument;
    }
    if (options.animate) {
        return show_animation(path, options, out);
    }
    Image image{};
    status = load_image(path.c_str(), image);
    if (!takt::is_ok(status)) {
        write_file_error("cannot read", file.value(), status, out);
        return status;
    }
    Canvas canvas{};
    status = convert(image, options.convert, canvas);
    if (!takt::is_ok(status)) {
        out.write(std::string_view{"error: cannot convert the picture: "});
        out.line(takt::to_string(status));
        return status;
    }
    if (options.png) {
        RasterOptions raster_options{};
        raster_options.scale = options.scale;
        raster_options.color = options.text.color != ColorMode::kNone;
        Image raster_image{};
        status = rasterize(canvas, raster_options, raster_image);
        if (takt::is_ok(status)) {
            status = save_png(options.output.c_str(), raster_image);
        }
        if (!takt::is_ok(status)) {
            write_file_error("cannot write", options.output.view(), status, out);
            return status;
        }
        return takt::Status::kOk;
    }
    std::string text{};
    if (options.html) {
        write_html(canvas, options.text.color != ColorMode::kNone, text);
    } else {
        write_text(canvas, options.text, text);
    }
    if (options.has_output) {
        const takt::Span<const std::uint8_t> bytes{
            reinterpret_cast<const std::uint8_t*>(text.data()), text.size()};
        status = takt::write_file(options.output.c_str(), bytes, 0x1A4U);
        if (!takt::is_ok(status)) {
            write_file_error("cannot write", options.output.view(), status, out);
            return status;
        }
    } else {
        out.write(text);
    }
    return takt::Status::kOk;
}

[[nodiscard]] takt::Status run_ramps(const takt::CommandArguments& /*arguments*/,
                                       const takt::CommandOutput& out) noexcept {
    for (std::size_t index{0U}; index < kRamps.size(); ++index) {
        out.write(kRamps[index].name);
        out.write(std::string_view{"  "});
        out.write(kRamps[index].summary);
        out.write(std::string_view{"  \""});
        out.write(kRamps[index].glyphs);
        out.line(std::string_view{"\""});
    }
    return takt::Status::kOk;
}

constexpr std::string_view kImageUsage{
    "<file> [--columns=<n>] [--rows=<n>] [--aspect=<f>] [--mode=ramp|edges|blocks|braille]\n"
    "  [--ramp=<name> | --glyphs=<text>] [--dither=none|floyd-steinberg|atkinson|bayer4|bayer8]\n"
    "  [--levels=keep|stretch|equalize] [--contrast=<f>] [--brightness=<f>] [--gamma=<f>] [--invert]\n"
    "  [--edge-threshold=<f>] [--no-fill] [--color=none|16|256|truecolor] [--mono] [--html]\n"
    "  [--output=<file>] [--no-trim] [--png] [--scale=<n>] [--animate] [--loop=<n>]"};

}  // namespace

takt::Status add_image_commands(takt::CommandRegistry& registry) noexcept {
    takt::Status status{registry.add("image", "Turns a picture into ASCII art", kImageUsage, &run_image)};
    if (takt::is_ok(status)) {
        status = registry.add("ramps", "Lists the built-in character ramps", "", &run_ramps);
    }
    return status;
}

}  // namespace letter::cli
