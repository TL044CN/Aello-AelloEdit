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

#include <memory>

struct ImVec2;

namespace Aello {

class IRenderTarget;

} // namespace Aello

namespace Aello::GUI {

class ImGuiLayer;

} // namespace Aello::GUI

namespace Aello::Edit {

class SceneViewportLayer;

/// @brief Hosts SceneViewportLayer's offscreen render target as an ImGui::Image,
///        the same ImGui_ImplVulkan_AddTexture + cached VkDescriptorSet pattern
///        Aello_GUI::PreviewWindow already uses for AssetPreviewLayer
class ViewportPanel {
private:
    SceneViewportLayer* mScene = nullptr;          ///< Non-owning - set via setScene()
    Aello::GUI::ImGuiLayer* mImGuiLayer = nullptr; ///< Non-owning - set via setImGuiLayer()

    VkDescriptorSet mTextureId = VK_NULL_HANDLE;
    std::shared_ptr<IRenderTarget> mBoundTarget; ///< Which target mTextureId is currently registered for
    bool mDragging = false;
    bool mPanning = false;

    /// @brief Project the gizmo's 6 face centers into this frame's screen
    ///        space and draw an axis-name label ("X"/"-X"/"Y"/"-Y"/"Z"/"-Z")
    ///        over each one currently facing the camera - called from draw()
    /// @param imagePos Top-left of the (possibly letterboxed) rendered image,
    ///                 in ImGui window screen coordinates
    /// @param imageSize Size of the rendered image, in the same coordinates
    void drawGizmoLabels(const ImVec2& imagePos, const ImVec2& imageSize);

public:
    /// @param scene The scene to display the render target/orbit camera of
    void setScene(SceneViewportLayer* scene) {
        mScene = scene;
    }

    /// @param imguiLayer Where the gizmo's axis-name-label font comes from -
    ///                   mImGuiLayer->getExtraFonts() is read fresh every
    ///                   draw() call rather than caching an ImFont* up front,
    ///                   since ImGuiLayer::onAttach() (which actually loads
    ///                   its fonts) hasn't necessarily run yet by the time
    ///                   this is called from ChromeLayer's own constructor
    void setImGuiLayer(Aello::GUI::ImGuiLayer* imguiLayer) {
        mImGuiLayer = imguiLayer;
    }

    /// @brief Draw the panel
    void draw();
};

} // namespace Aello::Edit
