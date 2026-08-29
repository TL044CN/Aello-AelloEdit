/**
 * @file ViewportPanel.cpp
 * @author Shodan
 * @brief Displays the scene viewport render target within AelloEdit's UI
 * @version 0.1
 * @date 2026-08-29
 *
 * @copyright Copyright (c) 2026
 *
 */
#include "AelloEdit/Panels/ViewportPanel.hpp"

#include "AelloEdit/SceneViewportLayer.hpp"

#include <Aello/Camera/ICamera.hpp>
#include <Aello/Camera/OrbitCameraController.hpp>
#include <Aello/Platform/Vulkan/VulkanTexture.hpp>
#include <Aello/Renderer/IRenderTarget.hpp>

#include <imgui.h>

#include <backends/imgui_impl_vulkan.h>

#include <GLFW/glfw3.h>

#include <glm/glm.hpp>

namespace Aello::Edit {

void ViewportPanel::draw() {
    ImGui::Begin("Viewport", nullptr, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);

    if (not mScene || not mScene->hasWorldOpen()) {
        ImGui::TextDisabled("No world open - File > Open World or Entity...");
        ImGui::End();
        return;
    }

    const std::shared_ptr<IRenderTarget>& target = mScene->getRenderTarget();
    if (not target) {
        ImGui::TextDisabled("Viewport not ready.");
        ImGui::End();
        return;
    }

    if (target != mBoundTarget) {
        if (mTextureId != VK_NULL_HANDLE) ImGui_ImplVulkan_RemoveTexture(mTextureId);
        auto& texture = dynamic_cast<VulkanTexture&>(target->getTexture());
        mTextureId = ImGui_ImplVulkan_AddTexture(texture.getSampler(), texture.getImageView(),
                                                 VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        mBoundTarget = target;
    }

    // Stretched to fit the dockable panel's own current size, not drawn at the
    // render target's own fixed native resolution - avoids the scrollbars a
    // fixed-size Image() inside a smaller/resizable window would otherwise get.
    // The render target itself has no in-place resize (see SceneViewportLayer's
    // own doc comment), so this can distort aspect ratio rather than genuinely
    // re-rendering at the panel's resolution - a known simplification, not
    // attempted to fix here.
    ImVec2 imageSize = ImGui::GetContentRegionAvail();
    imageSize.x = std::max(imageSize.x, 1.0f);
    imageSize.y = std::max(imageSize.y, 1.0f);
    ImVec2 imagePos = ImGui::GetCursorScreenPos();
    ImGui::Image(reinterpret_cast<ImTextureID>(mTextureId), imageSize);

    ImGui::SetCursorScreenPos(imagePos);
    ImGui::InvisibleButton("##ViewportInput", imageSize);
    bool hovered = ImGui::IsItemHovered();
    ImGuiIO& io = ImGui::GetIO();
    OrbitCameraController& orbit = mScene->getOrbitController();

    if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        mDragging = true;
        orbit.onMouseButton(GLFW_MOUSE_BUTTON_LEFT, GLFW_PRESS);
    }
    if (mDragging && ImGui::IsMouseReleased(ImGuiMouseButton_Left)) {
        mDragging = false;
        orbit.onMouseButton(GLFW_MOUSE_BUTTON_LEFT, GLFW_RELEASE);
    }
    if (mDragging) orbit.onMouseMove(io.MouseDelta.x, io.MouseDelta.y);

    if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) mPanning = true;
    if (mPanning && ImGui::IsMouseReleased(ImGuiMouseButton_Right)) mPanning = false;
    if (mPanning && (io.MouseDelta.x != 0.0f || io.MouseDelta.y != 0.0f)) {
        if (ICamera* camera = mScene->getCamera()) {
            constexpr float cePanSpeed = 0.003f;
            float scale = cePanSpeed * orbit.getDistance();
            glm::vec3 pan =
                -camera->getRight() * (io.MouseDelta.x * scale) + camera->getUp() * (io.MouseDelta.y * scale);
            orbit.setTarget(orbit.getTarget() + pan);
        }
    }

    if (hovered && io.MouseWheel != 0.0f) orbit.onMouseScroll(io.MouseWheel);

    // Overlay controls, drawn on top of the image via cursor repositioning -
    // Reset View is the one "tool button" this gets for now; Select/Pan/Zoom
    // as distinct explicit tool modes (vs. always-on left-drag-orbit/right-
    // drag-pan/scroll-zoom, already working above) is a reasonable next step,
    // not attempted in this pass.
    ImGui::SetCursorScreenPos(ImVec2(imagePos.x + 6.0f, imagePos.y + 6.0f));
    if (ImGui::Button("Reset View")) {
        orbit.setTarget(glm::vec3(0.0f));
        orbit.setDistance(8.0f);
    }

    ImGui::End();
}

} // namespace Aello::Edit
