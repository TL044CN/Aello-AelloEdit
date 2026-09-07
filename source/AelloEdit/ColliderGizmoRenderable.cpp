/**
 * @file ColliderGizmoRenderable.cpp
 * @author Shodan
 * @brief Implementation of RColliderGizmos
 * @version 0.1
 * @date 2026-09-01
 *
 * @copyright Copyright (c) 2026
 *
 */
#include "AelloEdit/ColliderGizmoRenderable.hpp"

#include <Aello/Core/Exceptions.hpp>
#include <Aello/ECS/Registry.hpp>
#include <Aello/ECS/Transform.hpp>
#include <Aello/Renderer/IPipeline.hpp>
#include <Aello/Renderer/IRenderer.hpp>

#include <Aello_Physics/Components/Colliders.hpp>

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>

#include <array>
#include <cmath>
#include <utility>
#include <vector>

namespace Aello::Edit {

namespace {

using LineVertex = std::pair<glm::vec3, glm::vec3>; ///< position, colour
constexpr uint32_t ceCircleSegments = 32;
constexpr glm::vec3 ceColliderColor{0.35f, 1.0f, 0.45f};

void appendCircle(std::vector<LineVertex>& out, const glm::vec3& center, const glm::vec3& axisU, const glm::vec3& axisV,
                  float radius, const glm::vec3& color) {
    for (uint32_t i = 0; i < ceCircleSegments; ++i) {
        float a0 = glm::two_pi<float>() * static_cast<float>(i) / ceCircleSegments;
        float a1 = glm::two_pi<float>() * static_cast<float>(i + 1) / ceCircleSegments;
        glm::vec3 p0 = center + radius * (std::cos(a0) * axisU + std::sin(a0) * axisV);
        glm::vec3 p1 = center + radius * (std::cos(a1) * axisU + std::sin(a1) * axisV);
        out.emplace_back(p0, color);
        out.emplace_back(p1, color);
    }
}

/// @brief Three great circles - a lat/long-ish wireframe ball
void appendWireSphere(std::vector<LineVertex>& out, const glm::vec3& center, float radius, const glm::vec3& color) {
    appendCircle(out, center, glm::vec3(1, 0, 0), glm::vec3(0, 1, 0), radius, color);
    appendCircle(out, center, glm::vec3(1, 0, 0), glm::vec3(0, 0, 1), radius, color);
    appendCircle(out, center, glm::vec3(0, 1, 0), glm::vec3(0, 0, 1), radius, color);
}

/// @brief The 12 edges of a box - axis-aligned when orientation is identity,
///        oriented otherwise
void appendWireBox(std::vector<LineVertex>& out, const glm::vec3& center, const glm::vec3& halfExtents,
                   const glm::quat& orientation, const glm::vec3& color) {
    std::array<glm::vec3, 8> corners{};
    for (int i = 0; i < 8; ++i) {
        glm::vec3 sign((i & 1) ? 1.0f : -1.0f, (i & 2) ? 1.0f : -1.0f, (i & 4) ? 1.0f : -1.0f);
        corners[i] = center + orientation * (sign * halfExtents);
    }
    constexpr int edges[12][2] = {{0, 1}, {1, 3}, {3, 2}, {2, 0}, {4, 5}, {5, 7},
                                  {7, 6}, {6, 4}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
    for (const auto& edge : edges) {
        out.emplace_back(corners[edge[0]], color);
        out.emplace_back(corners[edge[1]], color);
    }
}

/// @brief A square patch plus a short normal stub - the plane is infinite, this
///        is only a locator at `center` on it
void appendPlanePatch(std::vector<LineVertex>& out, const glm::vec3& center, const glm::vec3& normal,
                      const glm::vec3& color) {
    glm::vec3 n = glm::length(normal) > 0.0001f ? glm::normalize(normal) : glm::vec3(0, 1, 0);
    glm::vec3 up = std::abs(n.y) < 0.99f ? glm::vec3(0, 1, 0) : glm::vec3(1, 0, 0);
    glm::vec3 axisU = glm::normalize(glm::cross(n, up));
    glm::vec3 axisV = glm::cross(n, axisU);

    constexpr float ceHalf = 2.0f;
    glm::vec3 p0 = center + ceHalf * (axisU + axisV);
    glm::vec3 p1 = center + ceHalf * (axisU - axisV);
    glm::vec3 p2 = center + ceHalf * (-axisU - axisV);
    glm::vec3 p3 = center + ceHalf * (-axisU + axisV);
    out.emplace_back(p0, color);
    out.emplace_back(p1, color);
    out.emplace_back(p1, color);
    out.emplace_back(p2, color);
    out.emplace_back(p2, color);
    out.emplace_back(p3, color);
    out.emplace_back(p3, color);
    out.emplace_back(p0, color);
    out.emplace_back(center, color);
    out.emplace_back(center + n, color);
}

} // namespace

void RColliderGizmos::onInit(Aello::IRenderer& renderer) {
    mPipeline = renderer.getPipeline(mPipelineDesc).get();
}

void RColliderGizmos::collectDrawCommands(std::vector<DrawCommand>& out) const {
    if (mVertexCount == 0 || not mVertexBuffer) return;
    DrawCommand command;
    command.pipeline = mPipeline;
    command.vertexBuffer = mVertexBuffer.get();
    command.worldMatrix = glm::mat4(1.0f);
    out.push_back(std::move(command));
}

void RColliderGizmos::onDestroy(Aello::IRenderer& renderer) {
    if (not mVertexBuffer) return;
    if (auto pipeline = renderer.getPipeline(mPipelineDesc)) pipeline->destroyVertexBuffer(mVertexBuffer);
    mVertexBuffer.reset();
    mVertexCount = 0;
}

void RColliderGizmos::rebuild(Aello::IRenderer& renderer, Aello::Registry& registry,
                              std::optional<Aello::Entity> selected,
                              const std::function<bool(Aello::Entity)>& isVisible) {
    std::vector<LineVertex> vertices;

    if (selected && registry.isValid(*selected) && isVisible(*selected)) {
        Aello::Entity entity = *selected;
        glm::vec3 position(0.0f);
        glm::quat orientation(1.0f, 0.0f, 0.0f, 0.0f);
        if (const Aello::Transform* transform = registry.tryGet<Aello::Transform>(entity)) {
            position = transform->position;
            orientation = transform->orientation;
        }

        if (const auto* box = registry.tryGet<Physics::AABBCollider>(entity)) {
            appendWireBox(vertices, position + box->offset, box->halfExtents, glm::quat(1.0f, 0.0f, 0.0f, 0.0f),
                          ceColliderColor);
        }
        if (const auto* obb = registry.tryGet<Physics::OBBCollider>(entity)) {
            appendWireBox(vertices, position + orientation * obb->offset, obb->halfExtents, orientation,
                          ceColliderColor);
        }
        if (const auto* sphere = registry.tryGet<Physics::SphereCollider>(entity)) {
            appendWireSphere(vertices, position + sphere->offset, sphere->radius, ceColliderColor);
        }
        if (const auto* plane = registry.tryGet<Physics::PlaneCollider>(entity)) {
            bool hasTransform = registry.tryGet<Aello::Transform>(entity) != nullptr;
            glm::vec3 rawNormal = hasTransform ? orientation * plane->normal : plane->normal;
            glm::vec3 n = glm::length(rawNormal) > 0.0001f ? glm::normalize(rawNormal) : glm::vec3(0.0f, 1.0f, 0.0f);
            glm::vec3 center = (hasTransform ? position : glm::vec3(0.0f)) + n * plane->distance;
            appendPlanePatch(vertices, center, n, ceColliderColor);
        }
    }

    auto pipeline = renderer.getPipeline(mPipelineDesc);
    if (not pipeline) {
        throw Aello::Exceptions::RendererException("RColliderGizmos: gizmo pipeline not found");
    }

    if (mVertexBuffer) pipeline->destroyVertexBuffer(mVertexBuffer);
    mVertexBuffer.reset();
    mVertexCount = static_cast<uint32_t>(vertices.size());
    if (mVertexCount == 0) return;

    mVertexBuffer = pipeline->createVertexBuffer(mVertexCount, Aello::BufferUsage::Static);
    for (const LineVertex& vertex : vertices) {
        auto element = mVertexBuffer->createElement();
        element.setName("input.position", vertex.first);
        element.setName("input.color", vertex.second);
    }
    pipeline->uploadVertexBuffer(mVertexBuffer);
}

} // namespace Aello::Edit
