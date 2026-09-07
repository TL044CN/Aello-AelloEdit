/**
 * @file ViewportPanel.hpp
 * @author Shodan
 * @brief Dockable panel showing the live 3D scene view
 * @version 0.1
 * @date 2026-08-29
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include <vulkan/vulkan.h>

#include <functional>
#include <memory>
#include <utility>

struct ImVec2;

namespace Aello {

class IRenderTarget;

} // namespace Aello

namespace Aello::GUI {

class ImGuiLayer;

} // namespace Aello::GUI

namespace Aello::Edit {

class SceneViewportLayer;

/// @brief Hosts the scene viewport as an ImGui image.
/// @ingroup cpp_api
class ViewportPanel {
private:
    SceneViewportLayer* mScene = nullptr;          ///< Non-owning - set via setScene()
    Aello::GUI::ImGuiLayer* mImGuiLayer = nullptr; ///< Non-owning - set via setImGuiLayer()

    VkDescriptorSet mTextureId = VK_NULL_HANDLE;
    std::shared_ptr<IRenderTarget> mBoundTarget; ///< Which target mTextureId is currently registered for
    bool mDragging = false;
    bool mPanning = false;
    float mLeftDownX = 0.0f; ///< Screen position of last left-press.
    float mLeftDownY = 0.0f;

    /// Fired when viewport click changes the selection.
    std::function<void()> mOnEntitySelected;

    /// @brief Draw axis-name labels on gizmo faces facing the camera.
    /// @param imagePos Top-left of the rendered image in screen coordinates.
    /// @param imageSize Size of the rendered image.
    void drawGizmoLabels(const ImVec2& imagePos, const ImVec2& imageSize);

    /// @brief Draw hover highlight for entities under the cursor.
    void drawHoverHighlight(const ImVec2& imagePos, const ImVec2& imageSize);

    /// @brief Run ImGuizmo manipulator for the selected entity.
    void drawManipulator(const ImVec2& imagePos, const ImVec2& imageSize);

    /// @brief Run ImGuizmo manipulator for the selected collider.
    void drawColliderManipulator(const ImVec2& imagePos, const ImVec2& imageSize);

public:
    /// @param scene The scene to display.
    void setScene(SceneViewportLayer* scene) {
        mScene = scene;
    }

    /// @brief Set the selection callback.
    void setOnEntitySelected(std::function<void()> callback) {
        mOnEntitySelected = std::move(callback);
    }

    /// @param imguiLayer The ImGui layer for font resources.
    void setImGuiLayer(Aello::GUI::ImGuiLayer* imguiLayer) {
        mImGuiLayer = imguiLayer;
    }

    /// @brief Draw the panel
    void draw();
};

} // namespace Aello::Edit
