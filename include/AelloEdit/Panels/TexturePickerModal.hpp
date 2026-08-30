/**
 * @file TexturePickerModal.hpp
 * @author Shodan
 * @brief A modal picking a texture/atlas (or typing a raw path) for a material's
 *        texture binding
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

/// @brief Called with the chosen value and whether it's an asset id (true) or a
///        filesystem path (false). An empty value = "clear / flat colour".
using Callback = std::function<void(std::string value, bool isId)>;

/// @brief Queue opening the picker
/// @details Only one picker can be pending at a time.
/// @param resourceManager Its catalog (listCatalog()) supplies the atlas-tile
///                        and other asset ids the picker offers
/// @param projectDir The open project's root directory (textures/ and atlases/
///                   are searched under it for file picks)
/// @param currentValue The binding's current value, pre-filled into manual entry
/// @param callback Fired once, on a pick/confirm/clear (never on cancel)
void request(Aello::ResourceManager& resourceManager, const std::filesystem::path& projectDir,
             const std::string& currentValue, Callback callback);

/// @brief Draw the modal if it's open
void draw();

} // namespace Aello::Edit::TexturePickerModal
