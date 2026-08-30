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
///        not a nested tree
class ScenePanel {
private:
    SceneViewportLayer* mScene = nullptr; ///< Non-owning

    /// @brief Fired whenever a row is selected (including right after New
    ///        Entity)
    std::function<void()> mOnEntitySelected;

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
    
    /// @brief Draw the panel
    void draw();
};

} // namespace Aello::Edit
