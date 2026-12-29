cmake_minimum_required(VERSION 3.21)

project(letterwerk
    VERSION 0.1.0
    DESCRIPTION "Turns pictures and text into ASCII art"
    LANGUAGES CXX)

option(LETTER_BUILD_CLI "Build the command-line tool (letterwerk)" ${PROJECT_IS_TOP_LEVEL})
option(LETTER_BUILD_TESTS "Build the unit tests" ${PROJECT_IS_TOP_LEVEL})
option(LETTER_WARNINGS_AS_ERRORS "Treat warnings as errors in letterwerk's own code" ${PROJECT_IS_TOP_LEVEL})
option(LETTER_ENABLE_CLANG_TIDY "Run clang-tidy on letterwerk's own targets (external/ is not checked)" OFF)
# A parent project gets only the core, unless it asks for more: it then needs no imgui and glfw submodules.
if(PROJECT_IS_TOP_LEVEL)
    set(LETTER_BUILD_GUI_DEFAULT AUTO)
else()
    set(LETTER_BUILD_GUI_DEFAULT OFF)
endif()
set(LETTER_BUILD_GUI ${LETTER_BUILD_GUI_DEFAULT} CACHE STRING
    "Build the GUI (letterwerk-gui): ON, OFF or AUTO (where its system headers exist)")
set_property(CACHE LETTER_BUILD_GUI PROPERTY STRINGS ON OFF AUTO)

# The merge gate in the submodule hemmwerk builds everything with its own frozen flags. It turns this on itself
# (gate/gate.toml); no other build needs the submodule.
option(LETTER_HEMMWERK "Build with the frozen flags of the merge gate, for its checks" OFF)

if(NOT LETTER_HEMMWERK)  # the frozen flags contain -std=c++17
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_CXX_EXTENSIONS OFF)
endif()
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT LETTER_HEMMWERK AND NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Build type" FORCE)
endif()

if(MSVC)
    # CMake's default flags turn on exceptions and RTTI (/EHsc /GR). takt::options turns both off for
    # letterwerk's targets; removing the defaults here spares cl's warning D9025 about overriding them.
    string(REGEX REPLACE "(^| )/(EHsc|GR)( |$)" " " CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
endif()

# The options that every target of letterwerk links: taktwerk's compiler policy, or the flags of the merge gate.
set(LETTER_OPTIONS takt::options)
set(LETTER_TEST_OPTIONS takt::options)
if(LETTER_HEMMWERK)
    include(cmake/LetterHemmwerk.cmake)
endif()

# --- taktwerk: the foundation library (git submodule) -------------------------------------------------
# A parent project that already added taktwerk provides its targets: adding it a second time would define them
# twice. letterwerk then uses the parent's taktwerk, and its own submodule may stay empty.
if(TARGET takt::base)
    message(STATUS "letterwerk: using the taktwerk that ${CMAKE_PROJECT_NAME} already added")
else()
    if(NOT EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/external/taktwerk/CMakeLists.txt)
        message(FATAL_ERROR "external/taktwerk is missing: run `git submodule update --init external/taktwerk`")
    endif()
    # takt::options carries the compiler policy (warnings, no exceptions, no RTTI) of letterwerk's targets too.
    # These are normal variables, so they configure taktwerk without being written to the cache. letterwerk needs no
    # HTTPS client, so takt-net is not built.
    set(TAKT_WARNINGS_AS_ERRORS ${LETTER_WARNINGS_AS_ERRORS})
    set(TAKT_BUILD_TESTS OFF)
    set(TAKT_BUILD_EXAMPLES OFF)
    set(TAKT_INSTALL OFF)
    set(TAKT_BUILD_NET OFF)
    if(LETTER_HEMMWERK)
        letter_add_taktwerk_for_gate()
    else()
        add_subdirectory(external/taktwerk)
    endif()
endif()
# Where that taktwerk is: the tests use its harness.
get_target_property(LETTER_TAKT_DIR takt::base SOURCE_DIR)

# clang-tidy is applied per target, only to letterwerk's own targets: taktwerk (above) is checked in its own
# repository. The tidy preset turns it on.
include(cmake/LetterClangTidy.cmake)

# Third-party code built here (stb_image), with its warnings off and never tidied.
include(cmake/LetterThirdParty.cmake)

# The version header is generated from the project() version.
configure_file(cmake/version.hpp.in ${CMAKE_CURRENT_BINARY_DIR}/include/letter/version.hpp @ONLY)

if(LETTER_BUILD_TESTS)
    enable_testing()
endif()

add_subdirectory(core)
letter_enable_clang_tidy(letter-core letter_core_tests)

if(LETTER_BUILD_CLI)
    add_subdirectory(cli)
    letter_enable_clang_tidy(letter-cli)
endif()

# --- The GUI: Dear ImGui over GLFW and OpenGL 3 (external/imgui, external/glfw) -----------------------------
# On Linux GLFW needs the X11 and OpenGL headers:
#   sudo apt install libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libgl-dev
# AUTO builds the GUI where they exist and skips it, with a message, where they do not; ON makes them required.
set(letter_gui_possible TRUE)
if(LETTER_BUILD_GUI STREQUAL "OFF")
    set(letter_gui_possible FALSE)
elseif(NOT WIN32)
    find_package(X11 QUIET)
    find_package(OpenGL QUIET)
    if(NOT (X11_FOUND AND X11_Xrandr_FOUND AND X11_Xinerama_FOUND AND X11_Xcursor_FOUND AND X11_Xi_FOUND
            AND OPENGL_FOUND))
        if(LETTER_BUILD_GUI STREQUAL "ON")
            message(FATAL_ERROR "LETTER_BUILD_GUI=ON, but the X11 or OpenGL headers are missing (see CMakeLists.txt)")
        endif()
        message(STATUS "letterwerk-gui is not built: the X11 or OpenGL headers are missing (see CMakeLists.txt)")
        set(letter_gui_possible FALSE)
    endif()
endif()
if(letter_gui_possible)
    add_subdirectory(gui)
    letter_enable_clang_tidy(letterwerk-gui)
endif()

if(LETTER_HEMMWERK AND PROJECT_IS_TOP_LEVEL)
    # What the gate checks as code that ships. The GUI is not part of it: see gate/gate.toml.
    add_custom_target(product DEPENDS letter-core letter-cli)
    if(RT_BUILD_FUZZERS)
        add_subdirectory(fuzz)
    endif()
endif()
