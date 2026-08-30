/**
 * @file MaterialPickerModal.hpp
 * @author Shodan
 * @brief A modal picking a material (or typing a raw path/asset ID) for a
 *        component field that references one, e.g. SpriteComponent::materialPath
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

/// @brief Queue opening the picker
/// @details Only one picker can be pending at a time.
/// @param projectMaterialsDir The open project's materials/ directory
/// @param currentValue The field's current value, pre-filled into the manual
///                     entry field so re-opening the picker to tweak an
///                     existing reference doesn't lose it
/// @param callback Fired once, only on a successful pick/confirm (never on cancel)
void request(const std::filesystem::path& projectMaterialsDir, const std::string& currentValue, Callback callback);

/// @brief Draw the modal if it's open
void draw();

} // namespace Aello::Edit::MaterialPickerModal
