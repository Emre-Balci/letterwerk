/// @file commands.hpp
/// @brief The commands of the letterwerk tool.

#ifndef LETTER_CLI_COMMANDS_HPP
#define LETTER_CLI_COMMANDS_HPP

#include <cstddef>

#include "takt/cli/command_line.hpp"
#include "takt/core/status.hpp"

namespace letter::cli {

/// Room for the commands that add_commands() registers.
inline constexpr std::size_t kCommandCount{16U};

/// Registers every command of the tool.
/// @return kOk, or the first error of takt::CommandRegistry::add().
[[nodiscard]] takt::Status add_commands(takt::CommandRegistry& registry) noexcept;

}  // namespace letter::cli

#endif  // LETTER_CLI_COMMANDS_HPP
