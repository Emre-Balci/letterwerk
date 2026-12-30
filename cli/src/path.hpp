/// @file path.hpp
/// @brief File names from the command line, for the commands.

#ifndef LETTER_CLI_PATH_HPP
#define LETTER_CLI_PATH_HPP

#include <cstddef>
#include <string>
#include <string_view>

namespace letter::cli {

/// The longest file name that the commands take, in bytes: the limit of takt::write_file().
inline constexpr std::size_t kMaxPathBytes{4096U};

/// Copies @p text into @p path. @return false (the path is unchanged) if it is longer than kMaxPathBytes.
[[nodiscard]] inline bool assign_path(std::string& path, const std::string_view text) noexcept {
    const bool fits{text.size() <= kMaxPathBytes};
    if (fits) {
        path.assign(text);
    }
    return fits;
}

}  // namespace letter::cli

#endif  // LETTER_CLI_PATH_HPP
