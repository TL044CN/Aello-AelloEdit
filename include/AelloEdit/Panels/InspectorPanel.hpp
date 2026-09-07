/**
 * @file InspectorPanel.hpp
 * @author Shodan
 * @brief Reflection-driven property editor for the selected scene entity.
 * @version 0.2
 * @date 2026-08-29
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

namespace Aello::Edit {

class SceneViewportLayer;

/// @ingroup cpp_api
class InspectorPanel {
private:
    SceneViewportLayer* mScene = nullptr;
    /// @note This must outlive the panel

public:
    /// @param scene The scene whose selected entity will be inspected.
    void setScene(SceneViewportLayer* scene) {
        mScene = scene;
    }

    /// @brief Draw the panel's content into the open ImGui window.
    void drawContent();
};

} // namespace Aello::Edit
