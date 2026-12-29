/// @file about.hpp
/// @brief What the library is: its version.

#ifndef LETTER_APP_ABOUT_HPP
#define LETTER_APP_ABOUT_HPP

#include <string_view>

namespace letter {

/// @return the version of the library, "major.minor.patch": the project() version of CMakeLists.txt.
[[nodiscard]] std::string_view version() noexcept;

}  // namespace letter

#endif  // LETTER_APP_ABOUT_HPP
