/**
 * @file CameraGizmoRenderable.cpp
 * @author Shodan
 * @brief Implementation of RCameraGizmos
 * @version 0.1
 * @date 2026-09-03
 *
 * @copyright Copyright (c) 2026
 *
 */
#include "AelloEdit/CameraGizmoRenderable.hpp"

#include <Aello/Core/Exceptions.hpp>
#include <Aello/ECS/Registry.hpp>
#include <Aello/ECS/Transform.hpp>
#include <Aello/Renderer/CameraComponents.hpp>
#include <Aello/Renderer/IPipeline.hpp>
#include <Aello/Renderer/IRenderer.hpp>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>
#include <vector>

namespace Aello::Edit {

namespace {

using GizmoVertex = std::pair<glm::vec3, glm::vec3>; ///< position, colour

constexpr float ceUnselectedDim = 0.35f;
constexpr glm::vec3 ceCameraColor{0.30f, 0.68f, 1.0f};
constexpr glm::vec3 ceBodyColor{0.75f, 0.75f, 0.80f};
/// @brief The frustum / ortho box is truncated to this depth when the camera's
///        far plane is further - it still shows the field of view, near plane and
///        orientation without swamping the viewport
constexpr float ceMaxDrawDepth = 30.0f;

glm::vec3 tint(const glm::vec3& color, bool selected) {
    return selected ? glm::min(color * 1.4f, glm::vec3(1.0f)) : color * ceUnselectedDim;
}

/// @brief The 8 corners of a view volume in camera-local space (camera looks down
///        -Z): indices 0-3 the near face (bottom-left, bottom-right, top-right,
///        top-left), 4-7 the matching far face
std::array<glm::vec3, 8> volumeCorners(float halfWidthNear, float halfHeightNear, float halfWidthFar,
                                       float halfHeightFar, float nearPlane, float farPlane) {
    return {
        glm::vec3(-halfWidthNear, -halfHeightNear, -nearPlane), glm::vec3(halfWidthNear, -halfHeightNear, -nearPlane),
        glm::vec3(halfWidthNear, halfHeightNear, -nearPlane),   glm::vec3(-halfWidthNear, halfHeightNear, -nearPlane),
        glm::vec3(-halfWidthFar, -halfHeightFar, -farPlane),    glm::vec3(halfWidthFar, -halfHeightFar, -farPlane),
        glm::vec3(halfWidthFar, halfHeightFar, -farPlane),      glm::vec3(-halfWidthFar, halfHeightFar, -farPlane)};
}

void appendLine(std::vector<GizmoVertex>& out, const glm::mat4& worldMatrix, const glm::vec3& a, const glm::vec3& b,
                const glm::vec3& color) {
    out.emplace_back(glm::vec3(worldMatrix * glm::vec4(a, 1.0f)), color);
    out.emplace_back(glm::vec3(worldMatrix * glm::vec4(b, 1.0f)), color);
}

void appendWireBox(std::vector<GizmoVertex>& out, const glm::mat4& worldMatrix, const std::array<glm::vec3, 8>& c,
                   const glm::vec3& color) {
    static constexpr int edges[12][2] = {{0, 1}, {1, 2}, {2, 3}, {3, 0}, {4, 5}, {5, 6},
                                         {6, 7}, {7, 4}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
    for (const auto& edge : edges)
        appendLine(out, worldMatrix, c[edge[0]], c[edge[1]], color);
}

void appendQuad(std::vector<GizmoVertex>& out, const glm::mat4& worldMatrix, const glm::vec3& a, const glm::vec3& b,
                const glm::vec3& c, const glm::vec3& d, const glm::vec3& color) {
    for (const glm::vec3& p : {a, b, c, a, c, d})
        out.emplace_back(glm::vec3(worldMatrix * glm::vec4(p, 1.0f)), color);
}

void appendFilledBox(std::vector<GizmoVertex>& out, const glm::mat4& worldMatrix, const std::array<glm::vec3, 8>& c,
                     const glm::vec3& color) {
    appendQuad(out, worldMatrix, c[0], c[1], c[2], c[3], color); // near
    appendQuad(out, worldMatrix, c[5], c[4], c[7], c[6], color); // far
    appendQuad(out, worldMatrix, c[4], c[0], c[3], c[7], color); // left
    appendQuad(out, worldMatrix, c[1], c[5], c[6], c[2], color); // right
    appendQuad(out, worldMatrix, c[3], c[2], c[6], c[7], color); // top
    appendQuad(out, worldMatrix, c[4], c[5], c[1], c[0], color); // bottom
}

/// @brief A small box body behind the origin (the projection apex) plus 4 lines
///        tapering forward to a point, so the icon reads as a camera
void appendCameraBody(std::vector<GizmoVertex>& out, const glm::mat4& worldMatrix, const glm::vec3& color) {
    constexpr float hx = 0.30f;
    constexpr float hy = 0.22f;
    constexpr float frontZ = -0.14f; // toward the view direction
    constexpr float backZ = 0.42f;   // behind the apex
    std::array<glm::vec3, 8> body = {glm::vec3(-hx, -hy, frontZ), glm::vec3(hx, -hy, frontZ), glm::vec3(hx, hy, frontZ),
                                     glm::vec3(-hx, hy, frontZ),  glm::vec3(-hx, -hy, backZ), glm::vec3(hx, -hy, backZ),
                                     glm::vec3(hx, hy, backZ),    glm::vec3(-hx, hy, backZ)};
    appendWireBox(out, worldMatrix, body, color);

    constexpr glm::vec3 apex{0.0f, 0.0f, -0.5f};
    for (int sx : {-1, 1})
        for (int sy : {-1, 1})
            appendLine(out, worldMatrix, glm::vec3(sx * hx, sy * hy, frontZ), apex, color);
}

/// @brief A short arrow from the origin along -Z, marking an orthographic
///        camera's view direction
void appendViewArrow(std::vector<GizmoVertex>& out, const glm::mat4& worldMatrix, float length,
                     const glm::vec3& color) {
    glm::vec3 tip{0.0f, 0.0f, -length};
    appendLine(out, worldMatrix, glm::vec3(0.0f), tip, color);
    float headLength = length * 0.2f;
    float headWidth = length * 0.08f;
    for (int sx : {-1, 1})
        appendLine(out, worldMatrix, tip, tip + glm::vec3(sx * headWidth, 0.0f, headLength), color);
    for (int sy : {-1, 1})
        appendLine(out, worldMatrix, tip, tip + glm::vec3(0.0f, sy * headWidth, headLength), color);
}

glm::mat4 cameraWorldMatrix(Aello::Registry& registry, Aello::Entity entity) {
    glm::vec3 position(0.0f);
    glm::quat orientation(1.0f, 0.0f, 0.0f, 0.0f);
    if (const Aello::Transform* transform = registry.tryGet<Aello::Transform>(entity)) {
        position = transform->position;
        orientation = transform->orientation;
    }
    return glm::translate(glm::mat4(1.0f), position) * glm::mat4_cast(orientation);
}

bool isSameEntity(std::optional<Aello::Entity> selected, Aello::Entity entity) {
    return selected && selected->index == entity.index && selected->generation == entity.generation;
}

void uploadBuffer(Aello::IPipeline& pipeline, std::unique_ptr<Aello::VertexBuffer>& buffer, uint32_t& count,
                  const std::vector<GizmoVertex>& vertices) {
    if (buffer) pipeline.destroyVertexBuffer(buffer);
    buffer.reset();
    count = static_cast<uint32_t>(vertices.size());
    if (count == 0) return;

    buffer = pipeline.createVertexBuffer(count, Aello::BufferUsage::Static);
    for (const GizmoVertex& vertex : vertices) {
        auto element = buffer->createElement();
        element.setName("input.position", vertex.first);
        element.setName("input.color", vertex.second);
    }
    pipeline.uploadVertexBuffer(buffer);
}

} // namespace

void RCameraGizmos::onInit(Aello::IRenderer& renderer) {
    mLinePipeline = renderer.getPipeline(mLinePipelineDesc).get();
    mFillPipeline = renderer.getPipeline(mFillPipelineDesc).get();
}

void RCameraGizmos::collectDrawCommands(std::vector<DrawCommand>& out) const {
    if (mLineVertexCount != 0 && mLineBuffer) {
        DrawCommand command;
        command.pipeline = mLinePipeline;
        command.vertexBuffer = mLineBuffer.get();
        command.worldMatrix = glm::mat4(1.0f);
        out.push_back(std::move(command));
    }
    if (mFillVertexCount != 0 && mFillBuffer) {
        DrawCommand command;
        command.pipeline = mFillPipeline;
        command.vertexBuffer = mFillBuffer.get();
        command.worldMatrix = glm::mat4(1.0f);
        out.push_back(std::move(command));
    }
}

void RCameraGizmos::onDestroy(Aello::IRenderer& renderer) {
    if (mLineBuffer) {
        if (auto pipeline = renderer.getPipeline(mLinePipelineDesc)) pipeline->destroyVertexBuffer(mLineBuffer);
        mLineBuffer.reset();
        mLineVertexCount = 0;
    }
    if (mFillBuffer) {
        if (auto pipeline = renderer.getPipeline(mFillPipelineDesc)) pipeline->destroyVertexBuffer(mFillBuffer);
        mFillBuffer.reset();
        mFillVertexCount = 0;
    }
}

void RCameraGizmos::rebuild(Aello::IRenderer& renderer, Aello::Registry& registry,
                            std::optional<Aello::Entity> selected, float aspectRatio,
                            const std::function<bool(Aello::Entity)>& isVisible) {
    std::vector<GizmoVertex> lines;
    std::vector<GizmoVertex> fill;

    registry.each<Aello::PerspectiveCameraComponent>([&](Aello::Entity entity, Aello::PerspectiveCameraComponent& cam) {
        if (not isVisible(entity)) return;
        bool sel = isSameEntity(selected, entity);
        glm::mat4 world = cameraWorldMatrix(registry, entity);
        float drawFar = std::min(cam.farPlane, ceMaxDrawDepth);
        float tanHalfFovY = std::tan(glm::radians(cam.fovYDegrees) * 0.5f);
        float hn = cam.nearPlane * tanHalfFovY;
        float hf = drawFar * tanHalfFovY;
        std::array<glm::vec3, 8> corners =
            volumeCorners(hn * aspectRatio, hn, hf * aspectRatio, hf, cam.nearPlane, drawFar);

        appendWireBox(lines, world, corners, tint(ceCameraColor, sel));
        appendCameraBody(lines, world, tint(ceBodyColor, sel));
        if (sel) appendFilledBox(fill, world, corners, ceCameraColor);
    });

    registry.each<Aello::OrthographicCameraComponent>(
        [&](Aello::Entity entity, Aello::OrthographicCameraComponent& cam) {
            if (not isVisible(entity)) return;
            bool sel = isSameEntity(selected, entity);
            glm::mat4 world = cameraWorldMatrix(registry, entity);
            float drawFar = std::min(cam.farPlane, ceMaxDrawDepth);
            float halfHeight = cam.orthographicSize;
            float halfWidth = halfHeight * aspectRatio;
            std::array<glm::vec3, 8> corners =
                volumeCorners(halfWidth, halfHeight, halfWidth, halfHeight, cam.nearPlane, drawFar);

            appendWireBox(lines, world, corners, tint(ceCameraColor, sel));
            appendViewArrow(lines, world, std::min(drawFar, halfHeight * 2.0f), tint(ceCameraColor, sel));
            appendCameraBody(lines, world, tint(ceBodyColor, sel));
            if (sel) appendFilledBox(fill, world, corners, ceCameraColor);
        });

    auto linePipeline = renderer.getPipeline(mLinePipelineDesc);
    auto fillPipeline = renderer.getPipeline(mFillPipelineDesc);
    if (not linePipeline || not fillPipeline) {
        throw Aello::Exceptions::RendererException("RCameraGizmos: gizmo pipeline not found");
    }

    uploadBuffer(*linePipeline, mLineBuffer, mLineVertexCount, lines);
    uploadBuffer(*fillPipeline, mFillBuffer, mFillVertexCount, fill);
}

} // namespace Aello::Edit
