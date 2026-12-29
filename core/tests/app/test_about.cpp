#include <string_view>

#include "letter/app/about.hpp"
#include "letter/version.hpp"
#include "test_framework.hpp"

TEST_CASE(about_version_matches_the_generated_header) {
    CHECK(letter::version() == std::string_view{LETTER_VERSION_STRING});
    CHECK(letter::version().size() >= 5U);  // "0.1.0": three numbers and two dots at least
}
