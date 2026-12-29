/// @file texture.hpp
/// @brief A picture on the GPU, for ImGui::Image(): an OpenGL texture that is replaced as the picture changes.

#ifndef LETTER_GUI_TEXTURE_HPP
#define LETTER_GUI_TEXTURE_HPP

#include <cstdint>

#include "imgui.h"
#include "letter/image/image.hpp"

namespace letter::gui {

/// An OpenGL texture of RGBA8 pixels, drawn with nearest-neighbour filtering (the art's pixels stay sharp when
/// zoomed). Needs a current OpenGL context for its whole life: create and destroy it between the context's
/// creation and destruction.
class Texture final {
public:
    Texture() noexcept = default;
    ~Texture() noexcept;

    Texture(const Texture&) = delete;
    Texture& operator=(const Texture&) = delete;
    Texture(Texture&&) = delete;
    Texture& operator=(Texture&&) = delete;

    /// Replaces the texture's pixels with @p image (an empty picture clears it).
    void upload(const Image& image) noexcept;

    /// Deletes the texture.
    void clear() noexcept;

    [[nodiscard]] bool empty() const noexcept {
        return name_ == 0U;
    }

    [[nodiscard]] ImTextureID id() const noexcept {
        return static_cast<ImTextureID>(name_);
    }

    [[nodiscard]] std::uint32_t width() const noexcept {
        return width_;
    }

    [[nodiscard]] std::uint32_t height() const noexcept {
        return height_;
    }

private:
    std::uint32_t name_{0U};  ///< the OpenGL texture name; 0 for none
    std::uint32_t width_{0U};
    std::uint32_t height_{0U};
};

}  // namespace letter::gui

#endif  // LETTER_GUI_TEXTURE_HPP
