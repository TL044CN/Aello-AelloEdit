/**
 * @file InspectorPanel.hpp
 * @author Shodan
 * @brief Reflection-driven property editor for the selected scene entity,
 *        embedded in ChromeLayer's unified left-side property panel
 * @version 0.2
 * @date 2026-08-29
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

namespace Aello::Edit {

class SceneViewportLayer;

/// @brief The InspectorPanel is a reflection-driven property editor for the currently-selected
///        entity in the scene, embedded in ChromeLayer's unified left-side property panel.
/// @ingroup cpp_api
class InspectorPanel {
private:
    SceneViewportLayer* mScene = nullptr;
    /// @note This must outlive the panel

public:
    /// @param scene The scene to inspect the selected entity of
    void setScene(SceneViewportLayer* scene) {
        mScene = scene;
    }

    /// @brief Draw this panel's content into the currently-open ImGui window
    void drawContent();
};

} // namespace Aello::Edit
