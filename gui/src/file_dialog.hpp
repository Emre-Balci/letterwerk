/// @file file_dialog.hpp
/// @brief The system's dialog to choose a file to open.

#ifndef LETTER_GUI_FILE_DIALOG_HPP
#define LETTER_GUI_FILE_DIALOG_HPP

#include <cstdint>
#include <string>

#include "takt/core/status.hpp"

namespace letter::gui {

/// What the dialog chooses: it sets the dialog's title and its filter.
enum class FileKind : std::uint8_t {
    kPicture,  ///< PNM, BMP, PNG, JPEG, GIF
    kFont,     ///< a FIGlet font (.flf)
};

/// Shows the system's dialog to choose an existing file, and waits until the user closes it (the GUI does not draw
/// meanwhile). Windows: the common Open dialog (GetOpenFileNameW). Linux: `zenity --file-selection`, or
/// `kdialog --getopenfilename` when zenity is not installed.
/// @param[out] path the chosen file, UTF-8; empty when the user cancelled, and on error.
/// @return kOk (a path, or cancelled); kNotSupported when Linux has neither zenity nor kdialog;
///         kResourceLimit when the path is longer than the dialog's buffer; kInvalidArgument when the dialog fails.
[[nodiscard]] takt::Status choose_file(FileKind kind, std::string& path) noexcept;

}  // namespace letter::gui

#endif  // LETTER_GUI_FILE_DIALOG_HPP
