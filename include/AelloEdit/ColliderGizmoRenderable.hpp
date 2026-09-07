/**
 * @file ColliderGizmoRenderable.hpp
 * @author Shodan
 * @brief Wireframe editor gizmo for the selected entity's physics collider - a
 *        box for AABB/OBB colliders, a wire ball for spheres, a locator patch
 *        for planes
 * @version 0.1
 * @date 2026-09-01
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include <Aello/ECS/Entity.hpp>
#include <Aello/Renderer/IRenderable.hpp>
#include <Aello/Renderer/PipelineDesc.hpp>
#include <Aello/Renderer/VertexBuffer.hpp>

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>

namespace Aello::ECS {
class Registry;
} // namespace Aello::ECS

namespace Aello {

using Registry = ECS::Registry;

} // namespace Aello

namespace Aello::Edit {

/// @brief Wireframe gizmo for the selected entity's physics collider.
class RColliderGizmos : public Aello::IRenderable {
private:
    Aello::ResolvedPipelineDesc mPipelineDesc;
    Aello::IPipeline* mPipeline = nullptr;
    std::unique_ptr<Aello::VertexBuffer> mVertexBuffer;
    uint32_t mVertexCount = 0;

public:
    /// @param pipelineDesc LineList gizmo pipeline
    explicit RColliderGizmos(const Aello::ResolvedPipelineDesc& pipelineDesc) : mPipelineDesc(pipelineDesc) {}

    void onInit(Aello::IRenderer& renderer) override;
    void collectDrawCommands(std::vector<Aello::DrawCommand>& out) const override;
    void onDestroy(Aello::IRenderer& renderer) override;

    /// @brief Regenerate the wireframe from the selected entity's collider.
    /// @param renderer Used to allocate the vertex buffer
    /// @param registry Scene registry with collider components
    /// @param selected Selected entity, or nullptr for none
    /// @param isVisible Visibility predicate per entity
    void rebuild(Aello::IRenderer& renderer, Aello::Registry& registry, std::optional<Aello::Entity> selected,
                 const std::function<bool(Aello::Entity)>& isVisible);
};

} // namespace Aello::Edit
