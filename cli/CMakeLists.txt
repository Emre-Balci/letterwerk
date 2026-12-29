# letterwerk: the command-line front end of letter-core. Each command is a thin wrapper over a core function;
# the commands are registered in src/commands.cpp.
add_executable(letter-cli
    src/banner_command.cpp
    src/commands.cpp
    src/image_command.cpp
    src/main.cpp)
set_target_properties(letter-cli PROPERTIES OUTPUT_NAME letterwerk)
target_include_directories(letter-cli PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(letter-cli PRIVATE letter::core takt::takt ${LETTER_OPTIONS})
if(WIN32)
    # CommandLineToArgvW, for the UTF-8 arguments (src/main.cpp).
    target_link_libraries(letter-cli PRIVATE shell32)
endif()

if(LETTER_BUILD_TESTS)
    # Smoke tests of the tool itself; the behaviour of the core is tested in core/tests.
    add_test(NAME letter_cli.version COMMAND letter-cli version)
    set_tests_properties(letter_cli.version PROPERTIES PASS_REGULAR_EXPRESSION "^${PROJECT_VERSION}")

    set(letter_picture "${CMAKE_CURRENT_SOURCE_DIR}/tests/data/gradient.pgm")
    set(letter_gif "${CMAKE_CURRENT_SOURCE_DIR}/tests/data/blink.gif")

    add_test(NAME letter_cli.image COMMAND letter-cli image ${letter_picture} --columns=8 --rows=1)
    set_tests_properties(letter_cli.image PROPERTIES PASS_REGULAR_EXPRESSION "^ \\.-=\\+\\*%@\n")

    add_test(NAME letter_cli.image_invert
             COMMAND letter-cli image ${letter_picture} --columns=8 --rows=1 --invert)
    set_tests_properties(letter_cli.image_invert PROPERTIES PASS_REGULAR_EXPRESSION "^@%\\*\\+=-\\. *\n")

    add_test(NAME letter_cli.image_html
             COMMAND letter-cli image ${letter_picture} --columns=8 --rows=1 --html)
    set_tests_properties(letter_cli.image_html PROPERTIES PASS_REGULAR_EXPRESSION "<pre>\n \\.-=\\+\\*%@\n</pre>")

    add_test(NAME letter_cli.image_png
             COMMAND letter-cli image ${letter_picture} --columns=8 --rows=1 --png
                     --output=${CMAKE_CURRENT_BINARY_DIR}/gradient.png)

    add_test(NAME letter_cli.image_png_needs_output COMMAND letter-cli image ${letter_picture} --png)
    set_tests_properties(letter_cli.image_png_needs_output PROPERTIES WILL_FAIL TRUE)

    add_test(NAME letter_cli.image_png_and_html
             COMMAND letter-cli image ${letter_picture} --png --html
                     --output=${CMAKE_CURRENT_BINARY_DIR}/x.png)
    set_tests_properties(letter_cli.image_png_and_html PROPERTIES WILL_FAIL TRUE)

    add_test(NAME letter_cli.image_scale_without_png COMMAND letter-cli image ${letter_picture} --scale=2)
    set_tests_properties(letter_cli.image_scale_without_png PROPERTIES WILL_FAIL TRUE)

    add_test(NAME letter_cli.image_bad_scale
             COMMAND letter-cli image ${letter_picture} --png --scale=9
                     --output=${CMAKE_CURRENT_BINARY_DIR}/x.png)
    set_tests_properties(letter_cli.image_bad_scale PROPERTIES WILL_FAIL TRUE)

    add_test(NAME letter_cli.image_animate COMMAND letter-cli image ${letter_gif} --animate --columns=2 --rows=1)
    set_tests_properties(letter_cli.image_animate PROPERTIES PASS_REGULAR_EXPRESSION "\\[2J")

    add_test(NAME letter_cli.image_animate_with_output
             COMMAND letter-cli image ${letter_gif} --animate --output=${CMAKE_CURRENT_BINARY_DIR}/x.txt)
    set_tests_properties(letter_cli.image_animate_with_output PROPERTIES WILL_FAIL TRUE)

    add_test(NAME letter_cli.image_loop_without_animate COMMAND letter-cli image ${letter_gif} --loop=2)
    set_tests_properties(letter_cli.image_loop_without_animate PROPERTIES WILL_FAIL TRUE)

    add_test(NAME letter_cli.image_gif_first_frame COMMAND letter-cli image ${letter_gif} --columns=2 --rows=1)

    add_test(NAME letter_cli.ramps COMMAND letter-cli ramps)
    set_tests_properties(letter_cli.ramps PROPERTIES PASS_REGULAR_EXPRESSION "detailed  70 ASCII levels")

    add_test(NAME letter_cli.banner COMMAND letter-cli banner Hi)
    set_tests_properties(letter_cli.banner PROPERTIES PASS_REGULAR_EXPRESSION "#")

    add_test(NAME letter_cli.banner_png
             COMMAND letter-cli banner Hi --png --scale=2 --output=${CMAKE_CURRENT_BINARY_DIR}/hi.png)

    add_test(NAME letter_cli.banner_compact COMMAND letter-cli banner Hi --compact)
    set_tests_properties(letter_cli.banner_compact PROPERTIES PASS_REGULAR_EXPRESSION "▀|▄|█")

    add_test(NAME letter_cli.banner_no_text COMMAND letter-cli banner)
    set_tests_properties(letter_cli.banner_no_text PROPERTIES WILL_FAIL TRUE)

    add_test(NAME letter_cli.banner_bad_ink COMMAND letter-cli banner Hi --ink=ab)
    set_tests_properties(letter_cli.banner_bad_ink PROPERTIES WILL_FAIL TRUE)

    add_test(NAME letter_cli.banner_unknown_option COMMAND letter-cli banner Hi --colour=x)
    set_tests_properties(letter_cli.banner_unknown_option PROPERTIES WILL_FAIL TRUE)

    set(letter_font "${CMAKE_CURRENT_SOURCE_DIR}/tests/data/blocky.flf")

    add_test(NAME letter_cli.banner_font COMMAND letter-cli banner Hi --font=${letter_font})
    set_tests_properties(letter_cli.banner_font PROPERTIES PASS_REGULAR_EXPRESSION "#")

    add_test(NAME letter_cli.banner_font_missing COMMAND letter-cli banner Hi --font=no-such-font.flf)
    set_tests_properties(letter_cli.banner_font_missing PROPERTIES WILL_FAIL TRUE)

    add_test(NAME letter_cli.banner_font_with_ink
             COMMAND letter-cli banner Hi --font=${letter_font} --ink=@)
    set_tests_properties(letter_cli.banner_font_with_ink PROPERTIES WILL_FAIL TRUE)

    add_test(NAME letter_cli.unknown_option COMMAND letter-cli image ${letter_picture} --colour=256)
    set_tests_properties(letter_cli.unknown_option PROPERTIES WILL_FAIL TRUE)

    add_test(NAME letter_cli.bad_value COMMAND letter-cli image ${letter_picture} --mode=sketch)
    set_tests_properties(letter_cli.bad_value PROPERTIES WILL_FAIL TRUE)

    add_test(NAME letter_cli.missing_file COMMAND letter-cli image no-such-file.ppm)
    set_tests_properties(letter_cli.missing_file PROPERTIES WILL_FAIL TRUE)

    # A file name outside ASCII (and outside most ANSI code pages): on Windows it reaches load_image() as UTF-8
    # only through the arguments that main.cpp takes from GetCommandLineW().
    set(letter_unicode_picture "${CMAKE_CURRENT_BINARY_DIR}/çiçek-ğüşö-日本.pgm")
    file(COPY_FILE ${letter_picture} ${letter_unicode_picture})
    add_test(NAME letter_cli.unicode_file_name
             COMMAND letter-cli image ${letter_unicode_picture} --columns=8 --rows=1)
    set_tests_properties(letter_cli.unicode_file_name PROPERTIES PASS_REGULAR_EXPRESSION "^ \\.-=\\+\\*%@\n")

    add_test(NAME letter_cli.two_ramps
             COMMAND letter-cli image ${letter_picture} --ramp=simple --glyphs=ab)
    set_tests_properties(letter_cli.two_ramps PROPERTIES WILL_FAIL TRUE)
endif()
