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
#include <Aello/ECS/Registry.hpp>
#include <Aello/ECS/Transform.hpp>
#include <Aello/Platform/Vulkan/VulkanTexture.hpp>
#include <Aello/Renderer/IRenderTarget.hpp>
#include <Aello_GUI/Core/ImGuiLayer.hpp>
#include <Aello_Physics/Components/Colliders.hpp>

#include <imgui.h>

#include <ImGuizmo.h>

#include <backends/imgui_impl_vulkan.h>

#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <cmath>
#include <utility>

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

/// @brief Screen pixel -> the [-1,1] NDC the picking/label math expects (x
///        right, y down - the same mapping drawGizmoLabels() forward-projects)
std::pair<float, float> screenToNdc(const ImVec2& screen, const ImVec2& imagePos, const ImVec2& imageSize) {
    return {(screen.x - imagePos.x) / imageSize.x * 2.0f - 1.0f, (screen.y - imagePos.y) / imageSize.y * 2.0f - 1.0f};
}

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

void ViewportPanel::drawHoverHighlight(const ImVec2& imagePos, const ImVec2& imageSize) {
    if (mDragging || mPanning || ImGuizmo::IsOver() || ImGuizmo::IsUsing()) return;
    if (not ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows)) return;

    ICamera* camera = mScene->getCamera();
    if (not camera) return;

    ImVec2 mouse = ImGui::GetIO().MousePos;
    if (mouse.x < imagePos.x || mouse.x > imagePos.x + imageSize.x || mouse.y < imagePos.y ||
        mouse.y > imagePos.y + imageSize.y)
        return;

    auto [ndcX, ndcY] = screenToNdc(mouse, imagePos, imageSize);
    auto hit = mScene->pickEntityAtNdc(ndcX, ndcY);
    if (not hit) return;
    if (mScene->getSelectedEntity() == hit->entity) return; // already shown as the selection

    glm::mat4 viewProj = camera->getProjectionMatrix() * camera->getViewMatrix();
    glm::vec4 centreClip = viewProj * glm::vec4(hit->center, 1.0f);
    glm::vec4 edgeClip = viewProj * glm::vec4(hit->center + camera->getRight() * hit->radius, 1.0f);
    if (centreClip.w <= 0.0f || edgeClip.w <= 0.0f) return;

    auto toScreen = [&](const glm::vec4& clip) {
        return ImVec2(imagePos.x + ((clip.x / clip.w) * 0.5f + 0.5f) * imageSize.x,
                      imagePos.y + ((clip.y / clip.w) * 0.5f + 0.5f) * imageSize.y);
    };
    ImVec2 centre = toScreen(centreClip);
    ImVec2 edge = toScreen(edgeClip);
    float screenRadius =
        std::sqrt((edge.x - centre.x) * (edge.x - centre.x) + (edge.y - centre.y) * (edge.y - centre.y));

    ImGui::GetWindowDrawList()->AddCircle(centre, screenRadius, IM_COL32(255, 200, 60, 220), 32, 2.0f);
}

void ViewportPanel::drawManipulator(const ImVec2& imagePos, const ImVec2& imageSize) {
    using GizmoMode = SceneViewportLayer::GizmoMode;
    GizmoMode mode = mScene->getGizmoMode();
    if (mode == GizmoMode::None) return;
    if (mode == GizmoMode::Collider) {
        drawColliderManipulator(imagePos, imageSize);
        return;
    }

    auto selected = mScene->getSelectedEntity();
    ICamera* camera = mScene->getCamera();
    if (not selected || not camera) return;

    Transform* transform = mScene->getRegistry().tryGet<Transform>(*selected);
    if (not transform) return;

    auto glProjection = mScene->getGizmoGlProjection(imageSize.x / imageSize.y);
    if (not glProjection) return;

    ImGuizmo::SetOrthographic(false);
    ImGuizmo::SetDrawlist();
    ImGuizmo::SetRect(imagePos.x, imagePos.y, imageSize.x, imageSize.y);

    glm::mat4 view = camera->getViewMatrix();
    glm::mat4 model = glm::translate(glm::mat4(1.0f), transform->position) * glm::mat4_cast(transform->orientation) *
                      glm::scale(glm::mat4(1.0f), transform->scale);

    ImGuizmo::OPERATION op = ImGuizmo::TRANSLATE;
    if (mode == GizmoMode::Rotate)
        op = ImGuizmo::ROTATE;
    else if (mode == GizmoMode::Scale)
        op = ImGuizmo::SCALE;

    if (ImGuizmo::Manipulate(glm::value_ptr(view), glm::value_ptr(*glProjection), op, ImGuizmo::LOCAL,
                             glm::value_ptr(model)) &&
        ImGuizmo::IsUsing()) {
        glm::vec3 scale(glm::length(glm::vec3(model[0])), glm::length(glm::vec3(model[1])),
                        glm::length(glm::vec3(model[2])));
        glm::mat3 rotation(glm::vec3(model[0]) / scale.x, glm::vec3(model[1]) / scale.y, glm::vec3(model[2]) / scale.z);
        transform->position = glm::vec3(model[3]);
        transform->orientation = glm::quat_cast(rotation);
        transform->scale = scale;
        mScene->applyTransformEdit(*selected);
    }
}

void ViewportPanel::drawColliderManipulator(const ImVec2& imagePos, const ImVec2& imageSize) {
    auto selected = mScene->getSelectedEntity();
    ICamera* camera = mScene->getCamera();
    if (not selected || not camera) return;

    Registry& registry = mScene->getRegistry();
    Transform* transform = registry.tryGet<Transform>(*selected);
    if (not transform) return;

    auto* box = registry.tryGet<Physics::AABBCollider>(*selected);
    auto* obb = registry.tryGet<Physics::OBBCollider>(*selected);
    auto* sphere = registry.tryGet<Physics::SphereCollider>(*selected);
    if (not box && not obb && not sphere) return;

    auto glProjection = mScene->getGizmoGlProjection(imageSize.x / imageSize.y);
    if (not glProjection) return;

    glm::vec3 halfExtents = box ? box->halfExtents : obb ? obb->halfExtents : glm::vec3(sphere->radius);
    glm::vec3 localOffset = box ? box->offset : obb ? obb->offset : sphere->offset;
    glm::quat orientation = obb ? transform->orientation : glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    glm::vec3 worldCenter = transform->position + (obb ? orientation * localOffset : localOffset);

    glm::vec3 size = glm::max(halfExtents * 2.0f, glm::vec3(0.001f));
    glm::mat4 model =
        glm::translate(glm::mat4(1.0f), worldCenter) * glm::mat4_cast(orientation) * glm::scale(glm::mat4(1.0f), size);

    ImGuizmo::SetOrthographic(false);
    ImGuizmo::SetDrawlist();
    ImGuizmo::SetRect(imagePos.x, imagePos.y, imageSize.x, imageSize.y);

    glm::mat4 view = camera->getViewMatrix();
    const float localBounds[6] = {-0.5f, -0.5f, -0.5f, 0.5f, 0.5f, 0.5f};

    if (ImGuizmo::Manipulate(glm::value_ptr(view), glm::value_ptr(*glProjection), ImGuizmo::TRANSLATE, ImGuizmo::LOCAL,
                             glm::value_ptr(model), nullptr, nullptr, localBounds, nullptr)) {
        glm::vec3 newScale(glm::length(glm::vec3(model[0])), glm::length(glm::vec3(model[1])),
                           glm::length(glm::vec3(model[2])));
        glm::vec3 newCenter = glm::vec3(model[3]);
        glm::vec3 newHalfExtents = newScale * 0.5f;
        glm::vec3 newLocalOffset =
            obb ? glm::conjugate(orientation) * (newCenter - transform->position) : newCenter - transform->position;

        if (box) {
            box->halfExtents = newHalfExtents;
            box->offset = newLocalOffset;
        }
        if (obb) {
            obb->halfExtents = newHalfExtents;
            obb->offset = newLocalOffset;
        }
        if (sphere) {
            sphere->radius = glm::max(newScale.x, glm::max(newScale.y, newScale.z)) * 0.5f;
            sphere->offset = newLocalOffset;
        }
        mScene->applyColliderEdit(*selected);
    }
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

    ImVec2 avail = ImGui::GetContentRegionAvail();
    avail.x = std::max(avail.x, 1.0f);
    avail.y = std::max(avail.y, 1.0f);

    float targetAspect = mScene->getAspectRatio();
    ImVec2 imageSize = avail;
    if (avail.x / avail.y > targetAspect) {
        imageSize.x = avail.y * targetAspect;
    } else {
        imageSize.y = avail.x / targetAspect;
    }

    ImVec2 origin = ImGui::GetCursorScreenPos();
    ImVec2 imagePos((avail.x - imageSize.x) * 0.5f + origin.x, (avail.y - imageSize.y) * 0.5f + origin.y);
    ImGui::SetCursorScreenPos(imagePos);
    ImGui::Image(reinterpret_cast<ImTextureID>(mTextureId), imageSize);

    // In Play/Pause the viewport is just the running scene: no gizmo labels,
    // manipulators, hover highlight, click-to-pick or Reset View.
    if (not mScene->showEditorAids()) {
        ImGui::End();
        return;
    }

    drawGizmoLabels(imagePos, imageSize);

    ImGuiIO& io = ImGui::GetIO();
    OrbitCameraController& orbit = mScene->getOrbitController();

    bool nearGizmo = ImGuizmo::IsUsing() || ImGuizmo::IsUsingAny();
    if (auto selected = mScene->getSelectedEntity();
        selected && mScene->getGizmoMode() == SceneViewportLayer::GizmoMode::Collider && ImGuizmo::IsOver()) {
        nearGizmo = true;
    }
    if (auto selected = mScene->getSelectedEntity();
        selected && mScene->getGizmoMode() != SceneViewportLayer::GizmoMode::None) {
        if (Transform* t = mScene->getRegistry().tryGet<Transform>(*selected)) {
            if (ICamera* cam = mScene->getCamera()) {
                glm::vec4 clip = cam->getProjectionMatrix() * cam->getViewMatrix() * glm::vec4(t->position, 1.0f);
                if (clip.w > 0.0f) {
                    ImVec2 gp(imagePos.x + ((clip.x / clip.w) * 0.5f + 0.5f) * imageSize.x,
                              imagePos.y + ((clip.y / clip.w) * 0.5f + 0.5f) * imageSize.y);
                    float d = std::sqrt((io.MousePos.x - gp.x) * (io.MousePos.x - gp.x) +
                                        (io.MousePos.y - gp.y) * (io.MousePos.y - gp.y));
                    if (d < 0.16f * imageSize.y) nearGizmo = true;
                }
            }
        }
    }

    if (nearGizmo) {
        mDragging = false;
        mPanning = false;
        drawManipulator(imagePos, imageSize);
    } else {
        drawManipulator(imagePos, imageSize);
        drawHoverHighlight(imagePos, imageSize);

        ImGui::SetCursorScreenPos(imagePos);
        ImGui::SetNextItemAllowOverlap();
        ImGui::InvisibleButton("##ViewportInput", imageSize);
        bool hovered = ImGui::IsItemHovered();

        if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            mDragging = true;
            mLeftDownX = io.MousePos.x;
            mLeftDownY = io.MousePos.y;
            orbit.onMouseButton(GLFW_MOUSE_BUTTON_LEFT, GLFW_PRESS);
        }
        if (mDragging && ImGui::IsMouseReleased(ImGuiMouseButton_Left)) {
            mDragging = false;
            orbit.onMouseButton(GLFW_MOUSE_BUTTON_LEFT, GLFW_RELEASE);
            float dragDist = std::abs(io.MousePos.x - mLeftDownX) + std::abs(io.MousePos.y - mLeftDownY);
            if (dragDist < 3.0f) {
                auto [ndcX, ndcY] = screenToNdc(io.MousePos, imagePos, imageSize);
                auto hit = mScene->pickEntityAtNdc(ndcX, ndcY);
                if (hit)
                    mScene->select(hit->entity);
                else
                    mScene->clearSelection();
                if (mOnEntitySelected) mOnEntitySelected();
            }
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
    }

    ImGui::SetCursorScreenPos(ImVec2(imagePos.x + 6.0f, imagePos.y + 6.0f));
    if (ImGui::Button("Reset View")) {
        orbit.setTarget(glm::vec3(0.0f));
        orbit.setDistance(8.0f);
    }

    ImGui::End();
}

} // namespace Aello::Edit
