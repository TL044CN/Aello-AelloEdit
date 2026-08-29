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

/// @brief Called with the chosen material's path - either an existing file
///        picked from the list, or whatever text was typed into the manual
///        entry field (a bare asset ID is fine too, see draw()'s own doc
///        comment) - not fired at all if the user cancels
using Callback = std::function<void(std::string)>;

/// @brief Queue opening the picker - drawn (and its callback fired) from the
///        next draw() call onward
/// @details Only one picker can be pending at a time.
/// @param projectMaterialsDir The open project's materials/ directory
/// @param currentValue The field's current value, pre-filled into the manual
///                     entry field so re-opening the picker to tweak an
///                     existing reference doesn't lose it
/// @param callback Fired once, only on a successful pick/confirm (never on cancel)
void request(const std::filesystem::path& projectMaterialsDir, const std::string& currentValue, Callback callback);

/// @brief Draw the pending picker, if any, and fire its callback once the user
///        picks or confirms a value
/// @details Lists every `.xml`/`.mtl` file found directly under
///          `projectMaterialsDir` as a Selectable row (clicking one fires the
///          callback with that file's path immediately), plus a manual text
///          entry field (pre-filled with the field's current value) and a
///          "Use" button - not every material reference has to resolve to a
///          file that exists in this project's materials/ folder (e.g. a
///          ResourceManager-registered asset ID, see IMaterialAsset's own doc
///          comment on load() accepting either), so the picker never forces a
///          selection from the list. Call once per frame from an
///          ImGui-drawing layer's onRender().
void draw();

} // namespace Aello::Edit::MaterialPickerModal
