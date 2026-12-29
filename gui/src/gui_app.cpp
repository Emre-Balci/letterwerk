/// @file gui_app.cpp
/// @brief The GUI's state and its window.

#include "gui_app.hpp"

#include <algorithm>
#include <string_view>
#include <utility>

#include "letter/app/animation.hpp"
#include "letter/app/names.hpp"
#include "letter/codec/png.hpp"
#include "letter/limits.hpp"
#include "letter/output/writers.hpp"
#include "letter/render/ramp.hpp"
#include "letter/render/raster.hpp"
#include "letter/text/banner.hpp"
#include "takt/containers/span.hpp"
#include "takt/file/whole_file.hpp"
#include "imgui.h"

namespace letter::gui {

namespace {

/// Permissions of the files the GUI saves: 0644 (octal).
constexpr std::uint32_t kFilePermissions{0x1A4U};

constexpr int kMaxSide{static_cast<int>(kMaxCanvasSide)};

/// Copies @p text into @p buffer, cut to fit; the buffer always ends with a '\0'.
template <std::size_t N>
void copy_into(std::array<char, N>& buffer, const std::string_view text) noexcept {
    const std::size_t count{std::min(text.size(), N - 1U)};
    for (std::size_t index{0U}; index < count; ++index) {
        buffer[index] = text[index];
    }
    buffer[count] = '\0';
}

/// @return the text in @p buffer, up to its first '\0' (or all of it).
template <std::size_t N>
std::string_view text_of(const std::array<char, N>& buffer) noexcept {
    std::size_t length{0U};
    while ((length < N) && (buffer[length] != '\0')) {
        ++length;
    }
    return std::string_view{buffer.data(), length};
}

/// A combo box over a table of app/names.hpp. @return true when the user picked another value.
template <typename E, std::size_t N>
bool combo(const char* const label, const std::array<NamedValue<E>, N>& table, E& value) noexcept {
    bool changed{false};
    const std::string preview{name_of(table, value)};
    if (ImGui::BeginCombo(label, preview.c_str())) {
        for (const NamedValue<E>& entry : table) {
            const std::string name{entry.name};
            if (ImGui::Selectable(name.c_str(), entry.value == value)) {
                changed = entry.value != value;
                value = entry.value;
            }
            if (ImGui::IsItemHovered()) {
                const std::string summary{entry.summary};
                ImGui::SetTooltip("%s", summary.c_str());
            }
        }
        ImGui::EndCombo();
    }
    return changed;
}

/// @return the width that two buttons labelled @p first and @p second take on the same line after a field.
float two_buttons_width(const char* const first, const char* const second) noexcept {
    const ImGuiStyle& style{ImGui::GetStyle()};
    return ImGui::CalcTextSize(first, nullptr, true).x + ImGui::CalcTextSize(second, nullptr, true).x +
           (4.0F * style.FramePadding.x) + (2.0F * style.ItemSpacing.x);
}

takt::Status write_text_file(const std::string& path, const std::string& text) noexcept {
    return takt::write_file(
        path.c_str(),
        takt::Span<const std::uint8_t>{reinterpret_cast<const std::uint8_t*>(text.data()), text.size()},
        kFilePermissions);
}

}  // namespace

GuiApp::GuiApp() noexcept {
    copy_into(banner_text_, "letterwerk");
    copy_into(glyphs_, " .oO@");
    copy_into(save_path_, "art");
}

void GuiApp::open(const char* const path) noexcept {
    if (path == nullptr) {
        return;
    }
    if (path != picture_path_.data()) {
        copy_into(picture_path_, path);
    }
    std::vector<AnimationFrame> frames{};
    const takt::Status status{load_animation(picture_path_.data(), frames)};
    if (!takt::is_ok(status)) {
        report_status("Open", status);
        return;
    }
    frames_ = std::move(frames);
    frame_index_ = 0U;
    frame_started_ = ImGui::GetTime();
    source_ = Source::kPicture;
    dirty_ = true;
    report("Opened " + std::string{text_of(picture_path_)}, false);
}

void GuiApp::frame() noexcept {
    advance_animation();
    if (dirty_) {
        refresh();
    }
    const ImGuiViewport* const viewport{ImGui::GetMainViewport()};
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    constexpr ImGuiWindowFlags kFlags{ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                                      ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus};
    if (ImGui::Begin("letterwerk", nullptr, kFlags)) {
        const ImVec2 controls_size{ImGui::GetFontSize() * 24.0F, 0.0F};
        if (ImGui::BeginChild("controls", controls_size, ImGuiChildFlags_Borders | ImGuiChildFlags_ResizeX)) {
            draw_source();
            if (source_ == Source::kPicture) {
                draw_options();
                draw_adjustments();
            }
            draw_output();
        }
        ImGui::EndChild();
        ImGui::SameLine();
        draw_preview();
    }
    ImGui::End();
}

void GuiApp::draw_source() noexcept {
    ImGui::SeparatorText("Source");
    const bool picture{ImGui::RadioButton("Picture", source_ == Source::kPicture)};
    ImGui::SameLine();
    const bool banner{ImGui::RadioButton("Text banner", source_ == Source::kBanner)};
    if (picture && (source_ != Source::kPicture)) {
        source_ = Source::kPicture;
        dirty_ = true;
    }
    if (banner && (source_ != Source::kBanner)) {
        source_ = Source::kBanner;
        dirty_ = true;
    }
    if (source_ == Source::kPicture) {
        draw_picture_source();
    } else {
        draw_banner_source();
    }
}

void GuiApp::draw_picture_source() noexcept {
    ImGui::TextUnformatted("File (or drop one on the window):");
    ImGui::SetNextItemWidth(-two_buttons_width("Open", "Browse..."));
    const bool entered{ImGui::InputText("##picture", picture_path_.data(), picture_path_.size(),
                                        ImGuiInputTextFlags_EnterReturnsTrue)};
    ImGui::SameLine();
    const bool clicked{ImGui::Button("Open")};
    ImGui::SameLine();
    bool browsed{false};
    if (ImGui::Button("Browse...")) {
        browsed = browse(FileKind::kPicture, picture_path_);
    }
    if (entered || clicked || browsed) {
        open(picture_path_.data());
    }
    if (frames_.empty()) {
        return;
    }
    const Image& image{frames_[frame_index_].image};
    const std::string size{std::to_string(image.width()) + " x " + std::to_string(image.height()) + " pixels, " +
                           std::to_string(frames_.size()) + (frames_.size() == 1U ? " frame" : " frames")};
    ImGui::TextUnformatted(size.c_str());
    if (frames_.size() > 1U) {
        ImGui::Checkbox("Play", &playing_);
        ImGui::SameLine();
        int index{static_cast<int>(frame_index_)};
        const int last{static_cast<int>(frames_.size()) - 1};
        if (ImGui::SliderInt("Frame", &index, 0, last, "%d", ImGuiSliderFlags_AlwaysClamp)) {
            frame_index_ = static_cast<std::size_t>(std::clamp(index, 0, last));
            playing_ = false;
            dirty_ = true;
        }
    }
}

void GuiApp::draw_banner_source() noexcept {
    ImGui::TextUnformatted("Text:");
    const ImVec2 size{-1.0F, ImGui::GetTextLineHeight() * 4.5F};
    if (ImGui::InputTextMultiline("##text", banner_text_.data(), banner_text_.size(), size)) {
        dirty_ = true;
    }
    const bool built_in{ImGui::RadioButton("5 x 7", banner_font_ == BannerFont::kBuiltIn)};
    ImGui::SameLine();
    const bool compact{ImGui::RadioButton("Compact", banner_font_ == BannerFont::kCompact)};
    ImGui::SameLine();
    const bool figlet{ImGui::RadioButton("FIGlet font", banner_font_ == BannerFont::kFiglet)};
    if (built_in || compact || figlet) {
        if (built_in) {
            banner_font_ = BannerFont::kBuiltIn;
        } else if (compact) {
            banner_font_ = BannerFont::kCompact;
        } else {
            banner_font_ = BannerFont::kFiglet;
        }
        dirty_ = true;
    }
    if (banner_font_ != BannerFont::kFiglet) {
        return;
    }
    ImGui::SetNextItemWidth(-two_buttons_width("Load", "Browse..."));
    const bool entered{
        ImGui::InputText("##font", font_path_.data(), font_path_.size(), ImGuiInputTextFlags_EnterReturnsTrue)};
    ImGui::SameLine();
    const bool clicked{ImGui::Button("Load")};
    ImGui::SameLine();
    bool browsed{false};
    if (ImGui::Button("Browse...##font")) {
        browsed = browse(FileKind::kFont, font_path_);
    }
    if (entered || clicked || browsed) {
        load_font();
    }
}

bool GuiApp::browse(const FileKind kind, std::array<char, kPathSize>& path) noexcept {
    std::string chosen{};
    const takt::Status status{choose_file(kind, chosen)};
    if (status == takt::Status::kNotSupported) {
        report("No file dialog: install zenity or kdialog, or type the path.", true);
        return false;
    }
    if (!takt::is_ok(status)) {
        report_status("Browse", status);
        return false;
    }
    if (chosen.empty()) {
        return false;  // cancelled
    }
    if (chosen.size() >= path.size()) {
        report("The path is too long: " + chosen, true);
        return false;
    }
    copy_into(path, chosen);
    return true;
}

void GuiApp::load_font() noexcept {
    const takt::Status status{figlet_.load_file(font_path_.data())};
    report_status("Load the font", status);
    dirty_ = true;
}

void GuiApp::draw_options() noexcept {
    ImGui::SeparatorText("Art");
    if (ImGui::SliderInt("Columns", &columns_, 1, kMaxSide, "%d",
                         ImGuiSliderFlags_AlwaysClamp | ImGuiSliderFlags_Logarithmic)) {
        dirty_ = true;
    }
    if (ImGui::SliderInt("Rows", &rows_, 0, kMaxSide, rows_ == 0 ? "fit" : "%d",
                         ImGuiSliderFlags_AlwaysClamp | ImGuiSliderFlags_Logarithmic)) {
        dirty_ = true;
    }
    if (ImGui::SliderFloat("Cell aspect", &cell_aspect_, 0.1F, 2.0F, "%.2f", ImGuiSliderFlags_AlwaysClamp)) {
        dirty_ = true;
    }
    if (combo("Mode", kModeNames, mode_)) {
        dirty_ = true;
    }
    const std::string ramp_name{kRamps[ramp_index_].name};
    if (ImGui::BeginCombo("Ramp", custom_glyphs_ ? "own glyphs" : ramp_name.c_str())) {
        for (std::size_t index{0U}; index < kRamps.size(); ++index) {
            const std::string name{kRamps[index].name};
            if (ImGui::Selectable(name.c_str(), !custom_glyphs_ && (index == ramp_index_))) {
                ramp_index_ = index;
                custom_glyphs_ = false;
                dirty_ = true;
            }
        }
        if (ImGui::Selectable("own glyphs", custom_glyphs_)) {
            custom_glyphs_ = true;
            dirty_ = true;
        }
        ImGui::EndCombo();
    }
    if (custom_glyphs_ && ImGui::InputText("Glyphs", glyphs_.data(), glyphs_.size())) {
        dirty_ = true;
    }
    if (combo("Dither", kDitherNames, dither_)) {
        dirty_ = true;
    }
    if (mode_ == Mode::kEdges) {
        if (ImGui::SliderFloat("Edge threshold", &edge_threshold_, 0.01F, 1.5F, "%.2f",
                               ImGuiSliderFlags_AlwaysClamp)) {
            dirty_ = true;
        }
        if (ImGui::Checkbox("Fill between edges", &edge_fill_)) {
            dirty_ = true;
        }
    }
    if (ImGui::Checkbox("Colour", &color_)) {
        dirty_ = true;
    }
}

void GuiApp::draw_adjustments() noexcept {
    ImGui::SeparatorText("Brightness");
    if (combo("Levels", kLevelsNames, adjustments_.levels)) {
        dirty_ = true;
    }
    if (ImGui::SliderFloat("Contrast", &adjustments_.contrast, 0.0F, 4.0F, "%.2f", ImGuiSliderFlags_AlwaysClamp)) {
        dirty_ = true;
    }
    if (ImGui::SliderFloat("Brightness", &adjustments_.brightness, -1.0F, 1.0F, "%.2f",
                           ImGuiSliderFlags_AlwaysClamp)) {
        dirty_ = true;
    }
    if (ImGui::SliderFloat("Gamma", &adjustments_.gamma, 0.1F, 5.0F, "%.2f",
                           ImGuiSliderFlags_AlwaysClamp | ImGuiSliderFlags_Logarithmic)) {
        dirty_ = true;
    }
    if (ImGui::Checkbox("Invert", &adjustments_.invert)) {
        dirty_ = true;
    }
    if (ImGui::Button("Reset")) {
        adjustments_ = Adjustments{};
        dirty_ = true;
    }
}

void GuiApp::draw_output() noexcept {
    ImGui::SeparatorText("Save");
    ImGui::InputText("Name", save_path_.data(), save_path_.size());
    ImGui::SetItemTooltip("The file name without its extension; each button adds its own.");
    if (ImGui::Button("Text")) {
        save_text();
    }
    ImGui::SameLine();
    if (ImGui::Button("HTML")) {
        save_html();
    }
    ImGui::SameLine();
    if (ImGui::Button("PNG")) {
        save_picture();
    }
    ImGui::SameLine();
    if (ImGui::Button("Copy text")) {
        copy_text();
    }
    ImGui::SliderInt("PNG scale", &png_scale_, 1, static_cast<int>(kMaxRasterScale), "%d",
                     ImGuiSliderFlags_AlwaysClamp);
    if (!message_.empty()) {
        const ImVec4 colour{message_is_error_ ? ImVec4{1.0F, 0.45F, 0.45F, 1.0F} : ImVec4{0.55F, 0.9F, 0.55F, 1.0F}};
        ImGui::PushStyleColor(ImGuiCol_Text, colour);
        ImGui::PushTextWrapPos(0.0F);
        ImGui::TextUnformatted(message_.c_str());
        ImGui::PopTextWrapPos();
        ImGui::PopStyleColor();
    }
}

void GuiApp::draw_preview() noexcept {
    if (ImGui::BeginChild("preview", ImVec2{0.0F, 0.0F}, ImGuiChildFlags_Borders,
                          ImGuiWindowFlags_HorizontalScrollbar)) {
        if (texture_.empty()) {
            ImGui::TextUnformatted(source_ == Source::kPicture
                                       ? "Open a picture: press Browse, type its path and press Open, or drop the file here."
                                       : "Type some text.");
        } else {
            ImGui::SetNextItemWidth(ImGui::GetFontSize() * 12.0F);
            ImGui::SliderFloat("Zoom", &zoom_, 0.25F, 4.0F, "%.2f",
                               ImGuiSliderFlags_AlwaysClamp | ImGuiSliderFlags_Logarithmic);
            ImGui::SameLine();
            const std::string size{std::to_string(canvas_.columns()) + " x " + std::to_string(canvas_.rows()) +
                                   " cells"};
            ImGui::TextUnformatted(size.c_str());
            const ImVec2 image_size{static_cast<float>(texture_.width()) * zoom_,
                                    static_cast<float>(texture_.height()) * zoom_};
            ImGui::Image(texture_.id(), image_size);
        }
    }
    ImGui::EndChild();
}

void GuiApp::advance_animation() noexcept {
    const double now{ImGui::GetTime()};
    if (!playing_ || (source_ != Source::kPicture) || (frames_.size() < 2U)) {
        frame_started_ = now;
        return;
    }
    const double delay{static_cast<double>(playback_delay_ms(frames_[frame_index_].delay_ms)) / 1000.0};
    if ((now - frame_started_) >= delay) {
        frame_index_ = (frame_index_ + 1U) % frames_.size();
        frame_started_ = now;
        dirty_ = true;
    }
}

void GuiApp::refresh() noexcept {
    dirty_ = false;
    const takt::Status status{make_canvas()};
    if (!takt::is_ok(status)) {
        canvas_.clear();
        texture_.clear();
        report_status("Preview", status);
        return;
    }
    if (canvas_.empty()) {
        texture_.clear();
        return;
    }
    RasterOptions options{};
    options.color = color_;
    const takt::Status raster_status{rasterize(canvas_, options, raster_)};
    if (!takt::is_ok(raster_status)) {
        texture_.clear();
        report_status("Preview", raster_status);
        return;
    }
    texture_.upload(raster_);
    if (message_is_error_) {
        message_.clear();
        message_is_error_ = false;
    }
}

takt::Status GuiApp::make_canvas() noexcept {
    canvas_.clear();
    if (source_ == Source::kPicture) {
        if (frames_.empty()) {
            return takt::Status::kOk;
        }
        ConvertOptions options{};
        const takt::Status status{make_options(options)};
        if (!takt::is_ok(status)) {
            return status;
        }
        return convert(frames_[frame_index_].image, options, canvas_);
    }
    const std::string_view text{text_of(banner_text_)};
    if (text.empty()) {
        return takt::Status::kOk;
    }
    if (banner_font_ == BannerFont::kFiglet) {
        return render_figlet(figlet_, text, canvas_);
    }
    BannerOptions options{};
    options.compact = banner_font_ == BannerFont::kCompact;
    return render_banner(text, options, canvas_);
}

takt::Status GuiApp::make_options(ConvertOptions& options) const noexcept {
    options.columns = static_cast<std::uint32_t>(std::clamp(columns_, 1, kMaxSide));
    options.rows = static_cast<std::uint32_t>(std::clamp(rows_, 0, kMaxSide));
    options.cell_aspect = cell_aspect_;
    options.mode = mode_;
    const std::string_view glyphs{custom_glyphs_ ? text_of(glyphs_) : kRamps[ramp_index_].glyphs};
    const takt::Status status{options.ramp.assign(glyphs)};
    if (!takt::is_ok(status)) {
        return status;
    }
    options.dither = dither_;
    options.adjustments = adjustments_;
    options.edge_threshold = edge_threshold_;
    options.edge_fill = edge_fill_;
    options.block_color = color_;
    return takt::Status::kOk;
}

std::string GuiApp::save_name(const char* const extension) const noexcept {
    return std::string{text_of(save_path_)} + extension;
}

void GuiApp::save_text() noexcept {
    if (canvas_.empty()) {
        report("Nothing to save yet.", true);
        return;
    }
    std::string text{};
    write_text(canvas_, TextOptions{}, text);
    const std::string path{save_name(".txt")};
    const takt::Status status{write_text_file(path, text)};
    report_status(("Save " + path).c_str(), status);
}

void GuiApp::save_html() noexcept {
    if (canvas_.empty()) {
        report("Nothing to save yet.", true);
        return;
    }
    std::string html{};
    write_html(canvas_, color_, html);
    const std::string path{save_name(".html")};
    const takt::Status status{write_text_file(path, html)};
    report_status(("Save " + path).c_str(), status);
}

void GuiApp::save_picture() noexcept {
    if (canvas_.empty()) {
        report("Nothing to save yet.", true);
        return;
    }
    RasterOptions options{};
    options.scale = static_cast<std::uint32_t>(std::clamp(png_scale_, 1, static_cast<int>(kMaxRasterScale)));
    options.color = color_;
    Image picture{};
    takt::Status status{rasterize(canvas_, options, picture)};
    const std::string path{save_name(".png")};
    if (takt::is_ok(status)) {
        status = letter::save_png(path.c_str(), picture);
    }
    report_status(("Save " + path).c_str(), status);
}

void GuiApp::copy_text() noexcept {
    if (canvas_.empty()) {
        report("Nothing to copy yet.", true);
        return;
    }
    std::string text{};
    write_text(canvas_, TextOptions{}, text);
    ImGui::SetClipboardText(text.c_str());
    report("Copied " + std::to_string(canvas_.rows()) + " lines.", false);
}

void GuiApp::report(std::string text, const bool error) noexcept {
    message_ = std::move(text);
    message_is_error_ = error;
}

void GuiApp::report_status(const char* const action, const takt::Status status) noexcept {
    if (takt::is_ok(status)) {
        report(std::string{action} + ": done.", false);
    } else {
        report(std::string{action} + ": " + takt::to_string(status), true);
    }
}

}  // namespace letter::gui
