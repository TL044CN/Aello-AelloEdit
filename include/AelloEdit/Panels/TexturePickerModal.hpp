/**
 * @file TexturePickerModal.hpp
 * @author Shodan
 * @brief Modal to pick textures, atlases, or type paths.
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

namespace Aello {
class ResourceManager;
}

namespace Aello::Edit::TexturePickerModal {

/// Called with the chosen value and whether it is an asset ID or filesystem path.
using Callback = std::function<void(std::string value, bool isId)>;

/// @brief Queue opening the picker.
/// @note Only one picker can be pending at a time.
/// @param resourceManager Supplies available asset IDs via its catalog.
/// @param projectDir The project's root directory.
/// @param currentValue The binding's current value, pre-filled in manual entry.
/// @param callback Fired on pick, confirm, or clear (never on cancel).
void request(Aello::ResourceManager& resourceManager, const std::filesystem::path& projectDir,
             const std::string& currentValue, Callback callback);

/// @brief Draw the modal if it's open
void draw();

} // namespace Aello::Edit::TexturePickerModal
