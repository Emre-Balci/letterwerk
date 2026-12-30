# letter-core (letter::core): everything that is not user interface. The command-line tool (and a GUI
# later) are thin front ends over it. Headers are grouped by purpose in include/letter/<group>/, sources
# mirror them in src/<group>/ and tests in tests/<group>/ (docs/ARCHITECTURE.md describes the groups).
add_library(letter-core
    src/app/about.cpp
    src/app/animation.cpp
    src/app/convert.cpp
    src/codec/bmp.cpp
    src/codec/gif.cpp
    src/codec/png.cpp
    src/codec/pnm.cpp
    src/codec/stb.cpp
    src/image/image.cpp
    src/output/writers.cpp
    src/process/adjust.cpp
    src/process/resample.cpp
    src/process/sample_grid.cpp
    src/render/canvas.cpp
    src/render/glyphs.cpp
    src/render/quantize.cpp
    src/render/ramp.cpp
    src/render/raster.cpp
    src/text/banner.cpp
    src/text/figlet.cpp
    src/text/utf8.cpp)
add_library(letter::core ALIAS letter-core)

target_include_directories(letter-core
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
           ${PROJECT_BINARY_DIR}/include
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_features(letter-core PUBLIC cxx_std_17)
target_link_libraries(letter-core
    PUBLIC takt::base
    PRIVATE ${LETTER_OPTIONS} letter-stb letter-stb-write)

if(LETTER_BUILD_TESTS)
    add_subdirectory(tests)
endif()
