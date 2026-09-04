/**
 * @file ScriptPickerModal.hpp
 * @author Shodan
 * @brief A modal picking a script (or typing a raw name) for a component field
 *        that references one, e.g. ScriptComponent::script
 * @version 0.1
 * @date 2026-09-05
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include <filesystem>
#include <functional>
#include <string>

namespace Aello::Edit::ScriptPickerModal {

/// @brief Called with the chosen script's name (its file's stem)
using Callback = std::function<void(std::string)>;

/// @brief Queue opening the picker
/// @note Only one picker can be pending at a time.
/// @param projectScriptsDir The open project's scripts/ directory
/// @param currentValue The field's current value, pre-filled into the manual
///                     entry field so re-opening the picker to tweak an existing
///                     reference doesn't lose it
/// @param callback Fired once, only on a successful pick/confirm (never on cancel)
void request(const std::filesystem::path& projectScriptsDir, const std::string& currentValue, Callback&& callback);

/// @brief Draw the modal if it's open
void draw();

} // namespace Aello::Edit::ScriptPickerModal
