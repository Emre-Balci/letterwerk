/// @file file_dialog.cpp
/// @brief The system's dialog to choose a file to open: GetOpenFileNameW on Windows, zenity or kdialog on Linux.

#include "file_dialog.hpp"

#include <array>
#include <cstddef>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
// windows.h first: the others need its types.
#include <cderr.h>  // FNERR_BUFFERTOOSMALL
#include <commdlg.h>
#include <objbase.h>
#else
#include <sys/wait.h>

#include <cstdio>
#endif

namespace letter::gui {

namespace {

/// Room for the chosen path: Windows' long paths and Linux's PATH_MAX both fit.
constexpr std::size_t kMaxPathChars{4096U};

}  // namespace

#if defined(_WIN32)

namespace {

/// @return @p text (NUL-terminated) as UTF-8 in @p out; false if Windows cannot convert it.
bool to_utf8(const wchar_t* const text, std::string& out) noexcept {
    out.clear();
    const int bytes{::WideCharToMultiByte(CP_UTF8, 0, text, -1, nullptr, 0, nullptr, nullptr)};
    if (bytes <= 1) {
        return false;
    }
    out.resize(static_cast<std::size_t>(bytes));
    const bool ok{::WideCharToMultiByte(CP_UTF8, 0, text, -1, out.data(), bytes, nullptr, nullptr) == bytes};
    out.resize(ok ? (static_cast<std::size_t>(bytes) - 1U) : 0U);  // without the terminating NUL
    return ok;
}

}  // namespace

takt::Status choose_file(const FileKind kind, std::string& path) noexcept {
    path.clear();
    // The Explorer-style dialog uses the shell, which wants COM on the calling thread; S_FALSE (already
    // initialised) is balanced by CoUninitialize() too.
    const HRESULT com{::CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE)};
    std::array<wchar_t, kMaxPathChars> buffer{};
    OPENFILENAMEW dialog{};
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = ::GetActiveWindow();  // the GUI's window: the dialog is modal to it
    // Pairs of a name and its patterns, each ending with a NUL; the literal's own NUL ends the list.
    dialog.lpstrFilter = (kind == FileKind::kPicture)
                             ? L"Pictures\0*.pbm;*.pgm;*.ppm;*.pnm;*.bmp;*.png;*.jpg;*.jpeg;*.gif\0All files\0*.*\0"
                             : L"FIGlet fonts\0*.flf\0All files\0*.*\0";
    dialog.lpstrFile = buffer.data();
    dialog.nMaxFile = static_cast<DWORD>(buffer.size());
    dialog.lpstrTitle = (kind == FileKind::kPicture) ? L"Open a picture" : L"Load a FIGlet font";
    dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_EXPLORER;
    takt::Status status{takt::Status::kOk};
    if (::GetOpenFileNameW(&dialog) == 0) {
        const DWORD error{::CommDlgExtendedError()};
        if (error == FNERR_BUFFERTOOSMALL) {
            status = takt::Status::kResourceLimit;
        } else if (error != 0U) {
            status = takt::Status::kInvalidArgument;
        } else {
            // 0: the user cancelled.
        }
    } else if (!to_utf8(buffer.data(), path)) {
        status = takt::Status::kInvalidArgument;
    } else {
        // A path.
    }
    if (SUCCEEDED(com)) {
        ::CoUninitialize();
    }
    return status;
}

#else

namespace {

/// The exit status of the shell when neither dialog program is installed.
constexpr int kNoDialogProgram{127};

/// The shell command for @p kind: zenity if it is installed, else kdialog. Fixed text, no user input in it.
const char* dialog_command(const FileKind kind) noexcept {
    return (kind == FileKind::kPicture)
               ? "if command -v zenity >/dev/null 2>&1; then "
                 "zenity --file-selection --title='Open a picture' "
                 "--file-filter='Pictures | *.pbm *.pgm *.ppm *.pnm *.bmp *.png *.jpg *.jpeg *.gif' "
                 "--file-filter='All files | *' 2>/dev/null; "
                 "elif command -v kdialog >/dev/null 2>&1; then "
                 "kdialog --title 'Open a picture' --getopenfilename . "
                 "'*.pbm *.pgm *.ppm *.pnm *.bmp *.png *.jpg *.jpeg *.gif|Pictures' 2>/dev/null; "
                 "else exit 127; fi"
               : "if command -v zenity >/dev/null 2>&1; then "
                 "zenity --file-selection --title='Load a FIGlet font' "
                 "--file-filter='FIGlet fonts | *.flf' --file-filter='All files | *' 2>/dev/null; "
                 "elif command -v kdialog >/dev/null 2>&1; then "
                 "kdialog --title 'Load a FIGlet font' --getopenfilename . '*.flf|FIGlet fonts' 2>/dev/null; "
                 "else exit 127; fi";
}

}  // namespace

takt::Status choose_file(const FileKind kind, std::string& path) noexcept {
    path.clear();
    // Deviation (MISRA C++:2023 Rule 21.2.3): popen() runs a shell command, as system() does. The dialog is
    // another program; the command is a fixed string of this file, and nothing the user typed goes into it.
    // Deviation (MISRA C++:2023 Rule 30.0.1): the path comes back on the program's standard output, read with
    // <cstdio> (fread() into a bounded buffer).
    FILE* const pipe{::popen(dialog_command(kind), "r")};  // NOLINT(cert-env33-c): fixed command, see above
    if (pipe == nullptr) {
        return takt::Status::kNotSupported;
    }
    std::array<char, kMaxPathChars> buffer{};
    const std::size_t count{std::fread(buffer.data(), 1U, buffer.size(), pipe)};
    // Whatever is left (a path longer than the buffer) is read and dropped, so that the program can end.
    bool too_long{false};
    std::array<char, 256U> rest{};
    for (std::size_t round{0U}; (round < 4096U) && (std::fread(rest.data(), 1U, rest.size(), pipe) > 0U); ++round) {
        too_long = true;
    }
    const int status{::pclose(pipe)};
    if ((status != -1) && WIFEXITED(status) && (WEXITSTATUS(status) == kNoDialogProgram)) {
        return takt::Status::kNotSupported;
    }
    if (too_long || (count == buffer.size())) {
        return takt::Status::kResourceLimit;
    }
    // One line: the path, then a newline. Cancelled: nothing, and an exit status of 1.
    std::size_t length{count};
    while ((length > 0U) && ((buffer[length - 1U] == '\n') || (buffer[length - 1U] == '\r'))) {
        --length;
    }
    path.assign(buffer.data(), length);
    return takt::Status::kOk;
}

#endif

}  // namespace letter::gui
