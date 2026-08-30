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
#include <Aello_GUI/Core/ImGuiLayer.hpp>

#include <imgui.h>

#include <backends/imgui_impl_vulkan.h>

#include <GLFW/glfw3.h>

#include <glm/glm.hpp>

namespace {

/// @brief One of the gizmo cube's 6 face directions, paired with its label
struct GizmoAxisLabel {
    glm::vec3 normal;
    const char* text;
};

const GizmoAxisLabel cGizmoAxisLabels[6] = {
    {{1.0f, 0.0f, 0.0f}, "X"},   {{-1.0f, 0.0f, 0.0f}, "-X"}, {{0.0f, 1.0f, 0.0f}, "Y"},
    {{0.0f, -1.0f, 0.0f}, "-Y"}, {{0.0f, 0.0f, 1.0f}, "Z"},   {{0.0f, 0.0f, -1.0f}, "-Z"},
};

} // namespace

namespace Aello::Edit {

void ViewportPanel::drawGizmoLabels(const ImVec2& imagePos, const ImVec2& imageSize) {
    if (not mScene || not mImGuiLayer) return;
    const std::vector<ImFont*>& fonts = mImGuiLayer->getExtraFonts();
    if (fonts.empty() || not fonts[0]) return; // not loaded (yet, or failed) - see setImGuiLayer()'s own doc comment
    ImFont* labelFont = fonts[0];

    auto placement = mScene->getGizmoPlacement();
    ICamera* camera = mScene->getCamera();
    if (not placement || not camera) return;

    const auto& [gizmoPosition, gizmoSize] = *placement;
    float half = gizmoSize * 0.5f;
    glm::mat4 viewProj = camera->getProjectionMatrix() * camera->getViewMatrix();
    glm::vec3 forward = camera->getForward();

    ImDrawList* drawList = ImGui::GetWindowDrawList();
    ImGui::PushFont(labelFont);
    for (const GizmoAxisLabel& axis : cGizmoAxisLabels) {
        if (glm::dot(axis.normal, forward) >= 0.0f) continue; // faces away from the camera - not visible

        glm::vec4 clip = viewProj * glm::vec4(gizmoPosition + axis.normal * half, 1.0f);
        if (clip.w <= 0.0f) continue; // behind the camera
        float ndcX = clip.x / clip.w;
        float ndcY = clip.y / clip.w;
        if (ndcX < -1.0f || ndcX > 1.0f || ndcY < -1.0f || ndcY > 1.0f) continue; // outside the frustum

        ImVec2 screenPos(imagePos.x + (ndcX * 0.5f + 0.5f) * imageSize.x,
                         imagePos.y + (ndcY * 0.5f + 0.5f) * imageSize.y);
        ImVec2 textSize = ImGui::CalcTextSize(axis.text);
        screenPos.x -= textSize.x * 0.5f;
        screenPos.y -= textSize.y * 0.5f;
        drawList->AddText(screenPos, IM_COL32(255, 255, 255, 255), axis.text);
    }
    ImGui::PopFont();
}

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

    // Letterboxed to fit the dockable panel's own current size while
    // preserving the render target's own fixed aspect ratio - the render
    // target itself has no in-place resize (see SceneViewportLayer's own doc
    // comment), so filling the whole panel unconditionally would stretch/
    // distort the image; this keeps it an undistorted "view window" instead,
    // at the cost of (up to) a pair of empty bars along one axis.
    ImVec2 avail = ImGui::GetContentRegionAvail();
    avail.x = std::max(avail.x, 1.0f);
    avail.y = std::max(avail.y, 1.0f);

    float targetAspect = mScene->getAspectRatio();
    ImVec2 imageSize = avail;
    if (avail.x / avail.y > targetAspect) {
        imageSize.x = avail.y * targetAspect; // panel proportionally wider - bars left/right
    } else {
        imageSize.y = avail.x / targetAspect; // panel proportionally taller - bars top/bottom
    }

    ImVec2 origin = ImGui::GetCursorScreenPos();
    ImVec2 imagePos((avail.x - imageSize.x) * 0.5f + origin.x, (avail.y - imageSize.y) * 0.5f + origin.y);
    ImGui::SetCursorScreenPos(imagePos);
    ImGui::Image(reinterpret_cast<ImTextureID>(mTextureId), imageSize);

    drawGizmoLabels(imagePos, imageSize);

    ImGui::SetCursorScreenPos(imagePos);
    // Lets the Reset View button (drawn afterward, on top) correctly win
    // hover/clicks in its own sub-region instead of this InvisibleButton -
    // otherwise a click on the button also registered as an orbit-drag-start,
    // since IsItemHovered()/IsMouseClicked() below would both see it too.
    ImGui::SetNextItemAllowOverlap();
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
