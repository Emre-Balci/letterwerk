#include "letter/app/about.hpp"

#include "letter/version.hpp"

namespace letter {

std::string_view version() noexcept {
    return std::string_view{LETTER_VERSION_STRING};
}

}  // namespace letter
