/// @file main.cpp
/// @brief letterwerk-gui: a GLFW window with an OpenGL 3 context, Dear ImGui over it, and GuiApp drawing each frame.

#include <cstdio>

#include <GLFW/glfw3.h>

#include "gui_app.hpp"
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"

namespace {

constexpr int kWindowWidth{1280};
constexpr int kWindowHeight{800};

void on_glfw_error(const int code, const char* const description) noexcept {
    std::fprintf(stderr, "GLFW error %d: %s\n", code, (description != nullptr) ? description : "");
}

/// A file dropped on the window: the first one is opened.
void on_drop(GLFWwindow* const window, const int count, const char** const paths) noexcept {
    auto* const app{static_cast<letter::gui::GuiApp*>(glfwGetWindowUserPointer(window))};
    if ((app != nullptr) && (count > 0) && (paths != nullptr)) {
        app->open(paths[0]);
    }
}

/// Scales ImGui's sizes and font to the monitor's content scale (e.g. 1.5 at 150 % on Windows).
void apply_content_scale(GLFWwindow* const window) noexcept {
    float x_scale{1.0F};
    float y_scale{1.0F};
    glfwGetWindowContentScale(window, &x_scale, &y_scale);
    const float scale{(x_scale > 1.0F) ? x_scale : 1.0F};
    ImGui::GetStyle().ScaleAllSizes(scale);
    ImGui::GetIO().FontGlobalScale = scale;
}

/// Runs the window's loop until it is closed; opens @p path first if it is not null.
void run(GLFWwindow* const window, const char* const path) noexcept {
    letter::gui::GuiApp app{};
    if (path != nullptr) {
        app.open(path);
    }
    glfwSetWindowUserPointer(window, &app);
    glfwSetDropCallback(window, on_drop);
    while (glfwWindowShouldClose(window) == GLFW_FALSE) {
        glfwPollEvents();
        if (glfwGetWindowAttrib(window, GLFW_ICONIFIED) != 0) {
            glfwWaitEventsTimeout(0.1);
            continue;
        }
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();
        app.frame();
        ImGui::Render();
        int width{0};
        int height{0};
        glfwGetFramebufferSize(window, &width, &height);
        glViewport(0, 0, width, height);
        glClearColor(0.1F, 0.1F, 0.1F, 1.0F);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(window);
    }
    // app (and its texture) is destroyed here, while the OpenGL context still exists.
    glfwSetDropCallback(window, nullptr);
    glfwSetWindowUserPointer(window, nullptr);
}

}  // namespace

/// letterwerk-gui [picture]: the picture, if given, is opened at start.
int main(const int argc, char** const argv) {
    glfwSetErrorCallback(on_glfw_error);
    if (glfwInit() == GLFW_FALSE) {
        return 1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
    glfwWindowHint(GLFW_SCALE_TO_MONITOR, GLFW_TRUE);
    GLFWwindow* const window{glfwCreateWindow(kWindowWidth, kWindowHeight, "letterwerk", nullptr, nullptr)};
    if (window == nullptr) {
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;
    ImGui::StyleColorsDark();
    apply_content_scale(window);
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 130");

    run(window, ((argc > 1) && (argv != nullptr)) ? argv[1] : nullptr);

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
