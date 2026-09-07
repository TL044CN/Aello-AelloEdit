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

/// @brief Called with the chosen path or std::nullopt if cancelled
using PathCallback = std::function<void(std::optional<std::filesystem::path>)>;

/// @brief Called with the entered text or std::nullopt if cancelled
using TextCallback = std::function<void(std::optional<std::string>)>;

/// @brief Request a folder picker dialog.
/// @param title Dialog window title
/// @param callback Fired once when the dialog closes
void requestPickDirectory(const std::string& title, PathCallback callback);

/// @brief Request a file picker dialog.
/// @param title Dialog window title
/// @param filterPatterns File patterns to filter on (e.g. "*.world"). Empty
///                       means no filter.
/// @param callback Fired once when the dialog closes
void requestPickOpenFile(const std::string& title, const std::vector<std::string>& filterPatterns,
                         PathCallback callback);

/// @brief Request a text entry dialog.
/// @param title Dialog window title
/// @param prompt Label above the entry field
/// @param defaultText Pre-filled text
/// @param callback Fired once when the dialog closes
void requestPromptText(const std::string& title, const std::string& prompt, const std::string& defaultText,
                       TextCallback callback);

/// @brief Draw pending dialogs and fire their callbacks.
/// @note Call once per frame from an ImGui layer before ImGuiLayer.
void draw();

} // namespace Aello::Edit::FileDialog
