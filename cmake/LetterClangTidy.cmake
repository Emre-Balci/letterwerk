# Runs clang-tidy on letterwerk's own targets only, when LETTER_ENABLE_CLANG_TIDY is ON (CMakePresets.json's
# tidy preset). The CXX_CLANG_TIDY property is set per target instead of the CMAKE_CXX_CLANG_TIDY variable,
# because taktwerk (external/) is added by add_subdirectory() too and must not be tidied here: it is checked in
# its own repository, and .clang-tidy's HeaderFilterRegex excludes its headers. The top-level CMakeLists.txt
# passes letterwerk's targets after each add_subdirectory().

if(LETTER_ENABLE_CLANG_TIDY)
    find_program(LETTER_CLANG_TIDY_EXE NAMES clang-tidy clang-tidy-18 REQUIRED
        DOC "clang-tidy executable used by the tidy preset")
endif()

function(letter_enable_clang_tidy)
    if(NOT LETTER_ENABLE_CLANG_TIDY)
        return()
    endif()
    # Targets that this configuration does not build (the tests with LETTER_BUILD_TESTS=OFF) are not
    # created, hence the guard.
    foreach(target IN LISTS ARGN)
        if(TARGET ${target})
            set_target_properties(${target} PROPERTIES CXX_CLANG_TIDY "${LETTER_CLANG_TIDY_EXE}")
        endif()
    endforeach()
endfunction()
