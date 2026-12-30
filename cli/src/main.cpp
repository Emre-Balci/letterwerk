/// @file main.cpp
/// @brief letterwerk: the command-line tool.
///
///   letterwerk help          lists the commands
///   letterwerk help <name>   shows how to use one command
///   letterwerk version       prints the version
///   letterwerk image <file>  turns a picture into ASCII art (letterwerk help image lists the options)
///   letterwerk ramps         lists the built-in character ramps
///
/// On Windows, main()'s argv is in the ANSI code page, but the core takes UTF-8 paths and the art is UTF-8: the
/// arguments are taken again from GetCommandLineW() as UTF-8, the console is switched to UTF-8 output, and its
/// virtual terminal mode is turned on so that the ANSI colour escapes work (Windows 10 and later).

#include <cstdio>
#include <string_view>

#if defined(_WIN32)
#include <cstddef>
#include <string>
#include <vector>

// Deviation (MISRA C++:2023 Rule 19.0.2): the Windows headers are configured through macros.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shellapi.h>
#endif

#include "commands.hpp"
#include "takt/cli/command_line.hpp"
#include "takt/core/status.hpp"

namespace {

void write_stdout(const std::string_view text) noexcept {
    // Ignored: when the output is gone, there is nowhere left to report it.
    static_cast<void>(std::fwrite(text.data(), 1U, text.size(), stdout));
}

#if defined(_WIN32)
/// The command line as UTF-8 arguments, and pointers to them in the form main() receives.
class Utf8Arguments final {
public:
    /// Takes the arguments from GetCommandLineW(); on any failure, empty (main() then keeps its own argv).
    Utf8Arguments() noexcept {
        int count{0};
        wchar_t** const wide{::CommandLineToArgvW(::GetCommandLineW(), &count)};
        if (wide != nullptr) {
            bool ok{count > 0};
            for (int index{0}; ok && (index < count); ++index) {
                ok = append(wide[index]);
            }
            static_cast<void>(::LocalFree(static_cast<HLOCAL>(wide)));  // it can only fail for a bad handle
            if (ok) {
                for (const std::string& argument : storage_) {
                    pointers_.push_back(argument.c_str());
                }
            } else {
                storage_.clear();
            }
        }
    }

    [[nodiscard]] bool empty() const noexcept {
        return pointers_.empty();
    }

    [[nodiscard]] int count() const noexcept {
        return static_cast<int>(pointers_.size());
    }

    [[nodiscard]] const char* const* values() const noexcept {
        return pointers_.data();
    }

private:
    /// Converts one argument; false if Windows cannot convert it.
    bool append(const wchar_t* const argument) noexcept {
        const int bytes{::WideCharToMultiByte(CP_UTF8, 0, argument, -1, nullptr, 0, nullptr, nullptr)};
        bool ok{bytes > 0};
        if (ok) {
            std::string converted(static_cast<std::size_t>(bytes), '\0');
            ok = ::WideCharToMultiByte(CP_UTF8, 0, argument, -1, converted.data(), bytes, nullptr, nullptr) == bytes;
            converted.resize(static_cast<std::size_t>(bytes) - 1U);  // without the terminating NUL
            storage_.push_back(converted);
        }
        return ok;
    }

    std::vector<std::string> storage_{};
    std::vector<const char*> pointers_{};
};

/// UTF-8 output and ANSI escapes on a console; nothing changes when stdout is a file or a pipe.
void prepare_console() noexcept {
    static_cast<void>(::SetConsoleOutputCP(CP_UTF8));  // without it, only the glyphs look wrong
    const HANDLE out{::GetStdHandle(STD_OUTPUT_HANDLE)};
    DWORD mode{0U};
    if ((out != INVALID_HANDLE_VALUE) && (::GetConsoleMode(out, &mode) != 0)) {
        // Ignored: Windows before 10 cannot, and shows the escapes as text.
        static_cast<void>(::SetConsoleMode(out, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING));
    }
}
#endif

}  // namespace

int main(const int argc, const char* const* const argv) {
#if defined(_WIN32)
    prepare_console();
    const Utf8Arguments utf8{};
    const int count{utf8.empty() ? argc : utf8.count()};
    const char* const* const values{utf8.empty() ? argv : utf8.values()};
#else
    const int count{argc};
    const char* const* const values{argv};
#endif
    takt::CommandLine<letter::cli::kCommandCount> cli{};
    const takt::CommandOutput out{&write_stdout};
    takt::Status status{letter::cli::add_commands(cli)};
    if (takt::is_ok(status)) {
        status = cli.execute(count, values, out);
    } else {
        out.line(std::string_view{"error: could not register the commands"});
    }
    return takt::is_ok(status) ? 0 : 1;
}
