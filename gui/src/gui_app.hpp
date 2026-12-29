/// @file gui_app.hpp
/// @brief The GUI's state and its window: a picture or a text banner, the options, and a live preview of the art.

#ifndef LETTER_GUI_GUI_APP_HPP
#define LETTER_GUI_GUI_APP_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "file_dialog.hpp"
#include "letter/app/convert.hpp"
#include "letter/codec/gif.hpp"
#include "letter/image/image.hpp"
#include "letter/render/canvas.hpp"
#include "letter/text/figlet.hpp"
#include "takt/core/status.hpp"
#include "texture.hpp"

namespace letter::gui {

/// What the art is made from.
enum class Source : std::uint8_t {
    kPicture,  ///< a picture file (every frame of a GIF)
    kBanner,   ///< text drawn as a banner
};

/// How a banner is drawn.
enum class BannerFont : std::uint8_t {
    kBuiltIn,  ///< the 5 x 7 font, one cell per pixel
    kCompact,  ///< the 5 x 7 font with half blocks
    kFiglet,   ///< a FIGlet font file the user gives
};

/// The whole GUI. Everything runs on the GUI's thread, once per frame: frame() draws the window, and the art is
/// made again only when an option, the source or the shown frame changed.
class GuiApp final {
public:
    GuiApp() noexcept;

    /// Opens the picture file @p path (UTF-8), e.g. one dropped on the window.
    void open(const char* path) noexcept;

    /// Draws the window for one frame (between ImGui::NewFrame() and ImGui::Render()).
    void frame() noexcept;

private:
    static constexpr std::size_t kPathSize{1024U};
    static constexpr std::size_t kTextSize{4096U};

    void draw_source() noexcept;
    void draw_picture_source() noexcept;
    void draw_banner_source() noexcept;
    [[nodiscard]] bool browse(FileKind kind, std::array<char, kPathSize>& path) noexcept;
    void load_font() noexcept;
    void draw_options() noexcept;
    void draw_adjustments() noexcept;
    void draw_output() noexcept;
    void draw_preview() noexcept;
    void advance_animation() noexcept;
    void refresh() noexcept;
    [[nodiscard]] takt::Status make_canvas() noexcept;
    [[nodiscard]] takt::Status make_options(ConvertOptions& options) const noexcept;
    [[nodiscard]] std::string save_name(const char* extension) const noexcept;
    void save_text() noexcept;
    void save_html() noexcept;
    void save_picture() noexcept;
    void copy_text() noexcept;
    void report(std::string text, bool error) noexcept;
    void report_status(const char* action, takt::Status status) noexcept;

    // The source.
    Source source_{Source::kPicture};
    std::array<char, kPathSize> picture_path_{};
    std::vector<AnimationFrame> frames_{};
    std::size_t frame_index_{0U};
    double frame_started_{0.0};  ///< ImGui::GetTime() when the shown frame appeared
    bool playing_{true};
    std::array<char, kTextSize> banner_text_{};
    BannerFont banner_font_{BannerFont::kBuiltIn};
    std::array<char, kPathSize> font_path_{};
    FigletFont figlet_{};

    // The options of convert(), as the widgets hold them.
    int columns_{100};
    int rows_{0};
    float cell_aspect_{0.5F};
    Mode mode_{Mode::kRamp};
    std::size_t ramp_index_{0U};
    bool custom_glyphs_{false};
    std::array<char, kPathSize> glyphs_{};
    Dither dither_{Dither::kNone};
    Adjustments adjustments_{};
    float edge_threshold_{0.25F};
    bool edge_fill_{true};
    bool color_{true};

    // The art and its preview.
    Canvas canvas_{};
    Image raster_{};
    Texture texture_{};
    float zoom_{1.0F};
    bool dirty_{true};

    // Saving.
    std::array<char, kPathSize> save_path_{};
    int png_scale_{2};
    std::string message_{};
    bool message_is_error_{false};
};

}  // namespace letter::gui

#endif  // LETTER_GUI_GUI_APP_HPP
