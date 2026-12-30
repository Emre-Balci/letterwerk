# The tests use taktwerk's dependency-free harness (TEST_CASE, CHECK, REQUIRE; it works without exceptions):
# test_framework.hpp and test_main.cpp are taken from the submodule. A test's group is the directory it is in,
# and ctest runs one entry per group.
add_executable(letter_core_tests
    ${LETTER_TAKT_DIR}/tests/test_main.cpp
    app/test_about.cpp
    app/test_animation.cpp
    app/test_convert.cpp
    app/test_names.cpp
    codec/test_bmp.cpp
    codec/test_gif.cpp
    codec/test_png.cpp
    codec/test_pnm.cpp
    codec/test_stb.cpp
    image/test_image.cpp
    output/test_writers.cpp
    process/test_adjust.cpp
    process/test_resample.cpp
    process/test_sample_grid.cpp
    render/test_canvas.cpp
    render/test_glyphs.cpp
    render/test_quantize.cpp
    render/test_ramp.cpp
    render/test_raster.cpp
    text/test_banner.cpp
    text/test_figlet.cpp
    text/test_utf8.cpp)

target_include_directories(letter_core_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${LETTER_TAKT_DIR}/tests)
# letter-stb-write: stb_image_write, so that the tests can make PNG and JPEG pictures themselves
# (cmake/LetterThirdParty.cmake).
target_link_libraries(letter_core_tests PRIVATE letter::core ${LETTER_TEST_OPTIONS} letter-stb-write)

set(LETTER_CORE_TEST_GROUPS app codec image output process render text)
foreach(group IN LISTS LETTER_CORE_TEST_GROUPS)
    add_test(NAME letter_core_tests.${group} COMMAND letter_core_tests --group ${group})
    set_tests_properties(letter_core_tests.${group} PROPERTIES TIMEOUT 300)
endforeach()
