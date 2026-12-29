/// @file texture.cpp
/// @brief A picture on the GPU, for ImGui::Image().

#include "texture.hpp"

#include <GLFW/glfw3.h>  // includes the system's OpenGL header (OpenGL 1.1 is enough for textures)

namespace letter::gui {

Texture::~Texture() noexcept {
    clear();
}

void Texture::upload(const Image& image) noexcept {
    if (image.empty()) {
        clear();
        return;
    }
    if (name_ == 0U) {
        GLuint name{0U};
        glGenTextures(1, &name);
        name_ = std::uint32_t{name};  // GLuint is a 32-bit unsigned integer on every platform
    }
    glBindTexture(GL_TEXTURE_2D, GLuint{name_});
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    // Image's pixels are plain RGBA8 bytes, rows from the top: ImGui draws texture row 0 at the top.
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, static_cast<GLsizei>(image.width()),
                 static_cast<GLsizei>(image.height()), 0, GL_RGBA, GL_UNSIGNED_BYTE, image.pixels().data());
    glBindTexture(GL_TEXTURE_2D, 0U);
    width_ = image.width();
    height_ = image.height();
}

void Texture::clear() noexcept {
    if (name_ != 0U) {
        const GLuint name{name_};
        glDeleteTextures(1, &name);
    }
    name_ = 0U;
    width_ = 0U;
    height_ = 0U;
}

}  // namespace letter::gui
