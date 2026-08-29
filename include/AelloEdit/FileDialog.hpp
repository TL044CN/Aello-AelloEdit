/**
 * @file FileDialog.hpp
 * @author Shodan
 * @brief A self-contained ImGui folder/file/text picker dialog
 * @version 0.2
 * @date 2026-08-29
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace Aello::Edit::FileDialog {

/// @brief Called with the chosen path, or std::nullopt if the dialog was cancelled
using PathCallback = std::function<void(std::optional<std::filesystem::path>)>;

/// @brief Called with the entered text, or std::nullopt if the dialog was
///        cancelled or left empty
using TextCallback = std::function<void(std::optional<std::string>)>;

/// @brief Queue a "choose a folder" dialog - drawn (and its callback fired)
///        from the next draw() call onward, once the user confirms or cancels
/// @details An ImGui-drawn modal, not an OS-native dialog: this project has no
///          vendored native-dialog library, and shelling out to a CLI picker
///          (zenity, kdialog) makes correctness depend on what happens to be
///          installed on whatever machine AelloEdit runs on - a real portability
///          problem an earlier version of this file had. Self-contained instead:
///          works identically everywhere ImGui itself does. Only one dialog can
///          be pending at a time - a second request before the first resolves
///          replaces it (cancelling the first, its callback fires with
///          std::nullopt).
/// @param title The dialog's window title
/// @param callback Fired once, when the dialog closes
void requestPickDirectory(const std::string& title, PathCallback callback);

/// @brief Queue a "choose a file to open" dialog - see requestPickDirectory()'s
///        own doc comment for the general shape
/// @param title The dialog's window title
/// @param filterPatterns Patterns of the shape "*.ext" (or "*.multi.part.ext")
///                        the browser restricts its file list to - matched by
///                        simple suffix comparison, not full glob syntax. Empty
///                        means no restriction.
/// @param callback Fired once, when the dialog closes
void requestPickOpenFile(const std::string& title, const std::vector<std::string>& filterPatterns,
                         PathCallback callback);

/// @brief Queue a single-line text entry dialog - see requestPickDirectory()'s
///        own doc comment for the general shape
/// @param title The dialog's window title
/// @param prompt The label shown above the entry field
/// @param defaultText Pre-filled entry text
/// @param callback Fired once, when the dialog closes
void requestPromptText(const std::string& title, const std::string& prompt, const std::string& defaultText,
                       TextCallback callback);

/// @brief Draw whatever dialog is currently pending, if any, and fire its
///        callback once the user confirms or cancels
/// @details Call once per frame from an ImGui-drawing layer's onRender(),
///          before ImGuiLayer's own - same frame-ordering requirement as any
///          other panel's draw().
void draw();

} // namespace Aello::Edit::FileDialog
