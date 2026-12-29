# One program per parser: libFuzzer supplies main() and the input loop. The merge gate builds them (gate/gate.toml).
# Without this, libFuzzer does not see which code of the parsers an input reaches, and only guesses.
target_compile_options(letter-core PRIVATE -fsanitize=fuzzer-no-link)

function(letter_add_fuzzer name)
    add_executable(fuzz_${name} fuzz_${name}.cpp)
    target_link_libraries(fuzz_${name} PRIVATE letter::core ${LETTER_TEST_OPTIONS})
    target_compile_options(fuzz_${name} PRIVATE -fsanitize=fuzzer)
    target_link_options(fuzz_${name} PRIVATE -fsanitize=fuzzer)
endfunction()

letter_add_fuzzer(pnm)
letter_add_fuzzer(bmp)
letter_add_fuzzer(gif_layout)
letter_add_fuzzer(figlet)
