/// @file image_command.hpp
/// @brief The image and ramps commands of the letterwerk tool.

#ifndef LETTER_CLI_IMAGE_COMMAND_HPP
#define LETTER_CLI_IMAGE_COMMAND_HPP

#include "takt/cli/command_line.hpp"
#include "takt/core/status.hpp"

namespace letter::cli {

/// Registers the "image" and "ramps" commands.
/// @return kOk, or the first error of takt::CommandRegistry::add().
[[nodiscard]] takt::Status add_image_commands(takt::CommandRegistry& registry) noexcept;

}  // namespace letter::cli

#endif  // LETTER_CLI_IMAGE_COMMAND_HPP
