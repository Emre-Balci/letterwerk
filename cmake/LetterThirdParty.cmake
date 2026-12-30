# Third-party code that letterwerk compiles itself: stb_image and stb_image_write (external/stb, a git submodule at a fixed commit).
# It is not held to letterwerk's rules: its targets do not link takt::options, compile with warnings off and
# are never tidied. Its headers are SYSTEM includes, so they raise no warning in letterwerk's own code either.

if(NOT EXISTS ${PROJECT_SOURCE_DIR}/external/stb/stb_image.h)
    message(FATAL_ERROR "external/stb is missing: run `git submodule update --init external/stb`")
endif()

function(letter_third_party_options target)
    target_compile_features(${target} PRIVATE cxx_std_17)
    if(LETTER_HEMMWERK)
        # The gate wants the frozen code generation for foreign code too, but not its warnings.
        set(flags ${RT_COMPILE_FLAGS})
        list(FILTER flags EXCLUDE REGEX "^-W")
        target_compile_options(${target} PRIVATE ${flags})
    elseif(MSVC)
        target_compile_options(${target} PRIVATE /W0 /utf-8)
    else()
        target_compile_options(${target} PRIVATE -w)
    endif()
endfunction()

# stb_image: PNG, JPEG and GIF from memory (core/third_party/stb_image_impl.cpp); used by core/src/codec/stb.cpp.
add_library(letter-stb STATIC ${PROJECT_SOURCE_DIR}/core/third_party/stb_image_impl.cpp)
target_include_directories(letter-stb SYSTEM PUBLIC ${PROJECT_SOURCE_DIR}/external/stb)
letter_third_party_options(letter-stb)

# stb_image_write: PNG export (core/src/codec/png.cpp); the tests also make PNG and JPEG pictures with it.
add_library(letter-stb-write STATIC ${PROJECT_SOURCE_DIR}/core/third_party/stb_image_write_impl.cpp)
target_include_directories(letter-stb-write SYSTEM PUBLIC ${PROJECT_SOURCE_DIR}/external/stb)
letter_third_party_options(letter-stb-write)
