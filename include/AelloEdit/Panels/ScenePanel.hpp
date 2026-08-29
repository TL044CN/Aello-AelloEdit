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

#include <functional>

namespace Aello::Edit {

class SceneViewportLayer;

/// @brief Flat list of the SceneViewportLayer's live entities (no parent/child
///        relationship exists in Aello::Registry today, so this is a flat list,
///        not a nested tree - an honestly-scoped v1 given the engine's current
///        ECS, not an oversight). Selecting a row calls SceneViewportLayer::
///        select(), which InspectorPanel reads to know what to show, and fires
///        onEntitySelected (see setOnEntitySelected()) so ChromeLayer can
///        switch its shared left-side panel back to Entity mode. Also hosts
///        New Entity/Save/Delete - the entity-management actions that don't
///        belong to any one row's own attributes.
class ScenePanel {
private:
    SceneViewportLayer* mScene = nullptr; ///< Non-owning - set via setScene()

    /// @brief Fired whenever a row is selected (including right after New
    ///        Entity) - see setOnEntitySelected()
    std::function<void()> mOnEntitySelected;

public:
    /// @param scene The scene to list entities of - must outlive this panel, or
    ///              be re-set via another setScene() call first
    void setScene(SceneViewportLayer* scene) {
        mScene = scene;
    }

    /// @brief Set the callback fired whenever an entity is selected - wired by
    ///        ChromeLayer to switch its shared left-side panel back to Entity
    ///        mode (see ChromeLayer's own doc comment)
    void setOnEntitySelected(std::function<void()> callback) {
        mOnEntitySelected = std::move(callback);
    }

    /// @brief Draw the panel - call once per frame from an ImGui-drawing layer's
    ///        onRender(), before ImGuiLayer's own
    void draw();
};

} // namespace Aello::Edit
