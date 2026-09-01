/**
 * @file ScenePanel.hpp
 * @author Shodan
 * @brief Dockable panel showing the current scene's entity hierarchy
 * @version 0.1
 * @date 2026-08-29
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include "AelloEdit/PrimitiveMeshes.hpp"

#include <Aello/Core/Id.hpp>
#include <Aello/ECS/Entity.hpp>

#include <array>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace Aello::Edit {

class SceneViewportLayer;

/// @brief Flat list of the SceneViewportLayer's live entities (no parent/child
///        relationship exists in Aello::Registry today, so this is a flat list,
///        not a nested tree
class ScenePanel {
private:
    SceneViewportLayer* mScene = nullptr; ///< Non-owning

    /// @brief Fired whenever a row is selected (including right after New
    ///        Entity)
    std::function<void()> mOnEntitySelected;

    /// @brief Fired by the "To Prefab" button - the owner prompts for a name
    ///        and calls SceneViewportLayer::convertToPrefab()
    std::function<void(Entity)> mOnConvertToPrefab;

    /// @brief Fired by an "Add Primitive" menu pick - the owner calls
    ///        SceneViewportLayer::addPrimitive() and refreshes the browser
    std::function<void(PrimitiveKind)> mOnAddPrimitive;

    /// @name World-metadata edit buffers (fixed-size, the editor's convention)
    /// @details Re-synced from the open World's WorldMetadata every frame no ImGui
    ///          item is active - safe because every edit is written straight back
    ///          to the model, so the two only diverge when the model changed
    ///          underneath (a different World opened / its id was just minted)
    ///@{
    std::array<char, 256> mWorldNameBuf{};
    std::array<char, 128> mNewConstantKeyBuf{};
    std::vector<std::pair<std::string, std::array<char, 256>>> mConstantRows;
    ///@}

    /// @brief Draw the "World" section - name, gravity, and the constants map
    void drawWorldSection();

public:
    /// @param scene The scene to list entities of
    /// @note The scene must outlive this panel, or be re-set via another setScene() call first
    void setScene(SceneViewportLayer* scene) {
        mScene = scene;
    }

    /// @brief Set the callback fired whenever an entity is selected - wired by
    ///        ChromeLayer to switch its shared left-side panel back to Entity
    ///        mode (see ChromeLayer's own doc comment)
    /// @note This callback is called whenever an entity is selected in the panel.
    void setOnEntitySelected(std::function<void()> callback) {
        mOnEntitySelected = std::move(callback);
    }

    /// @brief Set the callback fired by the "To Prefab" button
    /// @param callback Takes the entity whose placement to convert
    void setOnConvertToPrefab(std::function<void(Entity)> callback) {
        mOnConvertToPrefab = std::move(callback);
    }

    /// @brief Set the callback fired by an "Add Primitive" menu pick
    void setOnAddPrimitive(std::function<void(PrimitiveKind)> callback) {
        mOnAddPrimitive = std::move(callback);
    }

    /// @brief Draw the panel
    void draw();
};

} // namespace Aello::Edit
