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

namespace Aello {

class IRenderTarget;

} // namespace Aello

namespace Aello::Edit {

class SceneViewportLayer;

/// @brief Hosts SceneViewportLayer's offscreen render target as an ImGui::Image,
///        the same ImGui_ImplVulkan_AddTexture + cached VkDescriptorSet pattern
///        Aello_GUI::PreviewWindow already uses for AssetPreviewLayer - re-binds
///        lazily whenever the sampled IRenderTarget changes identity (there's no
///        in-place resize on IRenderTarget, so a future resize-to-fit feature
///        would recreate it under this panel). Left-drag orbits, scroll zooms,
///        right-drag pans - driven directly against SceneViewportLayer::
///        getOrbitController(), not the normal input-event dispatch (see
///        SceneViewportLayer's own doc comment on why).
class ViewportPanel {
private:
    SceneViewportLayer* mScene = nullptr; ///< Non-owning - set via setScene()

    VkDescriptorSet mTextureId = VK_NULL_HANDLE;
    std::shared_ptr<IRenderTarget> mBoundTarget; ///< Which target mTextureId is currently registered for
    bool mDragging = false;
    bool mPanning = false;

public:
    /// @param scene The scene to display the render target/orbit camera of -
    ///              must outlive this panel, or be re-set via another
    ///              setScene() call first
    void setScene(SceneViewportLayer* scene) {
        mScene = scene;
    }

    /// @brief Draw the panel - call once per frame from an ImGui-drawing layer's
    ///        onRender(), before ImGuiLayer's own
    void draw();
};

} // namespace Aello::Edit
