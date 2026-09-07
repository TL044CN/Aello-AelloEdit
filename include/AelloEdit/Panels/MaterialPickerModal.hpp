/**
 * @file MaterialPickerModal.hpp
 * @author Shodan
 * @brief Modal to pick materials or type paths and asset IDs.
 * @version 0.1
 * @date 2026-08-30
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include <filesystem>
#include <functional>
#include <string>

namespace Aello::Edit::MaterialPickerModal {

/// @brief Called with the chosen material's path
using Callback = std::function<void(std::string)>;

/// @brief Queue opening the picker.
/// @note Only one picker can be pending at a time.
/// @param projectMaterialsDir The open project's materials/ directory.
/// @param currentValue The field's current value, pre-filled in the manual entry field.
/// @param callback Fired once on successful pick or confirm (never on cancel).
void request(const std::filesystem::path& projectMaterialsDir, const std::string& currentValue, Callback callback);

/// @brief Draw the modal if it's open
void draw();

} // namespace Aello::Edit::MaterialPickerModal
