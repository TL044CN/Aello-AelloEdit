/**
 * @file MeshPickerModal.hpp
 * @author Shodan
 * @brief Modal to pick meshes or type paths.
 * @version 0.1
 * @date 2026-08-31
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include <filesystem>
#include <functional>
#include <string>

namespace Aello::Edit::MeshPickerModal {

/// @brief Called with the chosen mesh's path
using Callback = std::function<void(std::string)>;

/// @brief Queue opening the picker.
/// @note Only one picker can be pending at a time.
/// @param projectModelsDir The open project's models/ directory.
/// @param currentValue The field's current value, pre-filled in the manual entry field.
/// @param callback Fired once on successful pick or confirm (never on cancel).
void request(const std::filesystem::path& projectModelsDir, const std::string& currentValue, Callback callback);

/// @brief Draw the modal if it's open
void draw();

} // namespace Aello::Edit::MeshPickerModal
