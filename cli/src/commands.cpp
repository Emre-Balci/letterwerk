#include "commands.hpp"

#include "letter/app/about.hpp"
#include "banner_command.hpp"
#include "image_command.hpp"

namespace letter::cli {

takt::Status add_commands(takt::CommandRegistry& registry) noexcept {
    takt::Status status{
        registry.add("version", "Prints the version", "",
                    [](const takt::CommandArguments& /*arguments*/, const takt::CommandOutput& out) noexcept {
                        out.line(version());
                        return takt::Status::kOk;
                    })};
    if (takt::is_ok(status)) {
        status = add_image_commands(registry);
    }
    if (takt::is_ok(status)) {
        status = add_banner_commands(registry);
    }
    return status;
}

}  // namespace letter::cli
