/// @file banner_command.hpp
/// @brief The banner command of the letterwerk tool.

#ifndef LETTER_CLI_BANNER_COMMAND_HPP
#define LETTER_CLI_BANNER_COMMAND_HPP

#include "takt/cli/command_line.hpp"
#include "takt/core/status.hpp"

namespace letter::cli {

/// Registers the "banner" command.
/// @return kOk, or the first error of takt::CommandRegistry::add().
[[nodiscard]] takt::Status add_banner_commands(takt::CommandRegistry& registry) noexcept;

}  // namespace letter::cli

#endif  // LETTER_CLI_BANNER_COMMAND_HPP
