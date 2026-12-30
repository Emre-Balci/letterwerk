# letterwerk-gui: the graphical front end of letter-core, with a live preview. Dear ImGui (external/imgui, v1.91.9)
# over GLFW (external/glfw, 3.4) and OpenGL 3, the same on Windows and Linux.

if(NOT EXISTS ${PROJECT_SOURCE_DIR}/external/imgui/imgui.h OR NOT EXISTS ${PROJECT_SOURCE_DIR}/external/glfw/CMakeLists.txt)
    message(FATAL_ERROR "external/imgui or external/glfw is missing: run `git submodule update --init`")
endif()

# GLFW: only the library, X11 only on Linux (WSLg runs X11 programs too).
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_WAYLAND OFF CACHE BOOL "" FORCE)
add_subdirectory(${PROJECT_SOURCE_DIR}/external/glfw ${CMAKE_BINARY_DIR}/glfw EXCLUDE_FROM_ALL)
# GLFW's headers (and the OpenGL header they include) are third-party: system includes for letterwerk's code.
get_target_property(letter_glfw_includes glfw INTERFACE_INCLUDE_DIRECTORIES)
set_target_properties(glfw PROPERTIES INTERFACE_SYSTEM_INCLUDE_DIRECTORIES "${letter_glfw_includes}")

# Dear ImGui with its GLFW and OpenGL 3 backends (the OpenGL 3 backend loads the functions it needs itself).
# Third-party: warnings off, never tidied, and, like letterwerk, no exceptions and no RTTI.
set(letter_imgui_dir ${PROJECT_SOURCE_DIR}/external/imgui)
add_library(letter-imgui STATIC
    ${letter_imgui_dir}/imgui.cpp
    ${letter_imgui_dir}/imgui_draw.cpp
    ${letter_imgui_dir}/imgui_tables.cpp
    ${letter_imgui_dir}/imgui_widgets.cpp
    ${letter_imgui_dir}/backends/imgui_impl_glfw.cpp
    ${letter_imgui_dir}/backends/imgui_impl_opengl3.cpp)
target_include_directories(letter-imgui SYSTEM PUBLIC ${letter_imgui_dir} ${letter_imgui_dir}/backends)
target_compile_definitions(letter-imgui PUBLIC IMGUI_DISABLE_OBSOLETE_FUNCTIONS)
letter_third_party_options(letter-imgui)
if(MSVC)
    target_compile_options(letter-imgui PRIVATE /GR- /EHs-c-)
    target_compile_definitions(letter-imgui PRIVATE _HAS_EXCEPTIONS=0)
else()
    target_compile_options(letter-imgui PRIVATE -fno-exceptions -fno-rtti)
endif()
target_link_libraries(letter-imgui PUBLIC glfw)
if(WIN32)
    target_link_libraries(letter-imgui PUBLIC opengl32)
else()
    find_package(OpenGL REQUIRED)
    target_link_libraries(letter-imgui PUBLIC OpenGL::GL)
endif()

add_executable(letterwerk-gui
    src/file_dialog.cpp
    src/gui_app.cpp
    src/main.cpp
    src/texture.cpp)
target_include_directories(letterwerk-gui PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(letterwerk-gui PRIVATE letter::core letter-imgui ${LETTER_OPTIONS})
if(WIN32)
    # A window program without a console, that still starts at main().
    set_target_properties(letterwerk-gui PROPERTIES WIN32_EXECUTABLE ON)
    # The Open dialog (comdlg32) and COM for it (ole32).
    target_link_libraries(letterwerk-gui PRIVATE comdlg32 ole32)
    if(MSVC)
        target_link_options(letterwerk-gui PRIVATE /ENTRY:mainCRTStartup)
    endif()
endif()
