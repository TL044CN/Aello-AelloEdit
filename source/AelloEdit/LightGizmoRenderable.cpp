/**
 * @file LightGizmoRenderable.cpp
 * @author Shodan
 * @brief Implementation of RLightGizmos
 * @version 0.1
 * @date 2026-08-30
 *
 * @copyright Copyright (c) 2026
 *
 */
#include "AelloEdit/LightGizmoRenderable.hpp"

#include <Aello/Core/Exceptions.hpp>
#include <Aello/ECS/Registry.hpp>
#include <Aello/ECS/Transform.hpp>
#include <Aello/Renderer/IPipeline.hpp>
#include <Aello/Renderer/IRenderer.hpp>
#include <Aello/Renderer/LightComponents.hpp>

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>

#include <cmath>
#include <utility>
#include <vector>

namespace Aello::Edit {

namespace {

using LineVertex = std::pair<glm::vec3, glm::vec3>; ///< position, colour
constexpr uint32_t ceCircleSegments = 32;
constexpr float ceUnselectedDim = 0.35f;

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

/// @brief Three great circles - a lat/long-ish wireframe ball for a point light
void appendWireSphere(std::vector<LineVertex>& out, const glm::vec3& center, float radius, const glm::vec3& color) {
    appendCircle(out, center, glm::vec3(1, 0, 0), glm::vec3(0, 1, 0), radius, color);
    appendCircle(out, center, glm::vec3(1, 0, 0), glm::vec3(0, 0, 1), radius, color);
    appendCircle(out, center, glm::vec3(0, 1, 0), glm::vec3(0, 0, 1), radius, color);
}

/// @brief Apex at `position`, opening along `direction` to a rim circle at
///        `length` with radius `length * tan(halfAngle)` - a spot light's cone
void appendCone(std::vector<LineVertex>& out, const glm::vec3& position, const glm::vec3& direction, float halfAngle,
                float length, const glm::vec3& color) {
    glm::vec3 dir = glm::length(direction) > 0.0001f ? glm::normalize(direction) : glm::vec3(0, 0, -1);
    glm::vec3 up = std::abs(dir.y) < 0.99f ? glm::vec3(0, 1, 0) : glm::vec3(1, 0, 0);
    glm::vec3 axisU = glm::normalize(glm::cross(dir, up));
    glm::vec3 axisV = glm::cross(dir, axisU);

    float rimRadius = length * std::tan(glm::clamp(halfAngle, 0.01f, glm::half_pi<float>() - 0.05f));
    glm::vec3 rimCenter = position + dir * length;
    appendCircle(out, rimCenter, axisU, axisV, rimRadius, color);

    for (uint32_t i = 0; i < 4; ++i) {
        float a = glm::half_pi<float>() * static_cast<float>(i);
        glm::vec3 rim = rimCenter + rimRadius * (std::cos(a) * axisU + std::sin(a) * axisV);
        out.emplace_back(position, color);
        out.emplace_back(rim, color);
    }
}

/// @brief A shaft + 3D arrowhead from `position` along `direction`
void appendArrow(std::vector<LineVertex>& out, const glm::vec3& position, const glm::vec3& direction, float length,
                 const glm::vec3& color) {
    glm::vec3 dir = glm::length(direction) > 0.0001f ? glm::normalize(direction) : glm::vec3(0, 0, -1);
    glm::vec3 up = std::abs(dir.y) < 0.99f ? glm::vec3(0, 1, 0) : glm::vec3(1, 0, 0);
    glm::vec3 axisU = glm::normalize(glm::cross(dir, up));
    glm::vec3 axisV = glm::cross(dir, axisU);

    glm::vec3 tip = position + dir * length;
    out.emplace_back(position, color);
    out.emplace_back(tip, color);

    float headLen = length * 0.25f;
    float headWidth = length * 0.12f;
    glm::vec3 headBase = tip - dir * headLen;
    for (uint32_t i = 0; i < 4; ++i) {
        float a = glm::half_pi<float>() * static_cast<float>(i);
        glm::vec3 fin = headBase + headWidth * (std::cos(a) * axisU + std::sin(a) * axisV);
        out.emplace_back(tip, color);
        out.emplace_back(fin, color);
    }
}

/// @brief A small R/G/B local-axis cross at every entity, so a Transform-only
///        entity (or one whose renderable isn't loaded) is still visible/clickable
void appendAxisCross(std::vector<LineVertex>& out, const glm::vec3& center, const glm::quat& orientation, float size,
                     float brightness) {
    glm::vec3 axes[3] = {orientation * glm::vec3(1, 0, 0), orientation * glm::vec3(0, 1, 0),
                         orientation * glm::vec3(0, 0, 1)};
    glm::vec3 colors[3] = {{brightness, 0, 0}, {0, brightness, 0}, {0, 0, brightness}};
    for (int i = 0; i < 3; ++i) {
        out.emplace_back(center, colors[i]);
        out.emplace_back(center + axes[i] * size, colors[i]);
    }
}

glm::vec3 transformPosition(Aello::Registry& registry, Aello::Entity entity) {
    return registry.has<Aello::Transform>(entity) ? registry.get<Aello::Transform>(entity).position : glm::vec3(0.0f);
}

glm::quat transformOrientation(Aello::Registry& registry, Aello::Entity entity) {
    return registry.has<Aello::Transform>(entity) ? registry.get<Aello::Transform>(entity).orientation
                                                  : glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
}

} // namespace

void RLightGizmos::onInit(Aello::IRenderer& renderer) {
    mPipeline = renderer.getPipeline(mPipelineDesc).get();
}

void RLightGizmos::collectDrawCommands(std::vector<DrawCommand>& out) const {
    if (mVertexCount == 0 || not mVertexBuffer) return;
    DrawCommand command;
    command.pipeline = mPipeline;
    command.vertexBuffer = mVertexBuffer.get();
    command.worldMatrix = glm::mat4(1.0f);
    out.push_back(std::move(command));
}

void RLightGizmos::onDestroy(Aello::IRenderer& renderer) {
    if (not mVertexBuffer) return;
    if (auto pipeline = renderer.getPipeline(mPipelineDesc)) pipeline->destroyVertexBuffer(mVertexBuffer);
    mVertexBuffer.reset();
    mVertexCount = 0;
}

void RLightGizmos::rebuild(Aello::IRenderer& renderer, Aello::Registry& registry, std::optional<Aello::Entity> selected,
                           const std::function<bool(Aello::Entity)>& isVisible) {
    static constexpr glm::vec3 ceLocalForward{0.0f, 0.0f, -1.0f};

    std::vector<LineVertex> vertices;

    auto tint = [&](Aello::Entity entity, const glm::vec3& lightColor) {
        bool isSelected = selected && selected->index == entity.index && selected->generation == entity.generation;
        glm::vec3 base = glm::max(lightColor, glm::vec3(0.15f));
        return isSelected ? glm::min(base * 1.4f, glm::vec3(1.0f)) : base * ceUnselectedDim;
    };

    registry.each<Aello::PointLightComponent>([&](Aello::Entity entity, Aello::PointLightComponent& light) {
        if (not isVisible(entity)) return;
        appendWireSphere(vertices, transformPosition(registry, entity), light.range, tint(entity, light.color));
    });
    registry.each<Aello::SpotLightComponent>([&](Aello::Entity entity, Aello::SpotLightComponent& light) {
        if (not isVisible(entity)) return;
        glm::vec3 dir = transformOrientation(registry, entity) * ceLocalForward;
        appendCone(vertices, transformPosition(registry, entity), dir, light.outerConeAngle, light.range,
                   tint(entity, light.color));
    });
    registry.each<Aello::DirectionalLightComponent>([&](Aello::Entity entity, Aello::DirectionalLightComponent& light) {
        if (not isVisible(entity)) return;
        glm::vec3 dir = transformOrientation(registry, entity) * ceLocalForward;
        appendArrow(vertices, transformPosition(registry, entity), dir, 2.0f, tint(entity, light.color));
    });
    registry.each<Aello::Transform>([&](Aello::Entity entity, Aello::Transform& transform) {
        if (not isVisible(entity)) return;
        bool isSelected = selected && selected->index == entity.index && selected->generation == entity.generation;
        appendAxisCross(vertices, transform.position, transform.orientation, 0.4f, isSelected ? 1.0f : 0.5f);
    });

    auto pipeline = renderer.getPipeline(mPipelineDesc);
    if (not pipeline) {
        throw Aello::Exceptions::RendererException("RLightGizmos: gizmo pipeline not found");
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
