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

/// @brief One LineList vertex buffer holding the collider wireframe for the
///        currently selected entity, rebuilt (see rebuild()) when the selection
///        or that entity's collider/Transform changes. Rendered directly in
///        SceneViewportLayer::onShadowPass(), never an ECS entity, never saved.
/// @details Reuses AelloEdit's gizmo_vert/gizmo_frag shaders (per-vertex
///          position + colour, flat unlit) and shares the LineList gizmo
///          pipeline with RLightGizmos.
/// @ingroup cpp_api
class RColliderGizmos : public Aello::IRenderable {
private:
    Aello::ResolvedPipelineDesc mPipelineDesc;
    std::unique_ptr<Aello::VertexBuffer> mVertexBuffer;
    uint32_t mVertexCount = 0;

public:
    /// @param pipelineDesc The LineList gizmo pipeline this renders against
    explicit RColliderGizmos(const Aello::ResolvedPipelineDesc& pipelineDesc) : mPipelineDesc(pipelineDesc) {}

    void onInit(Aello::IRenderer& renderer) override;
    void onRender(Aello::IPipeline& pipeline) override;
    void onDestroy(Aello::IRenderer& renderer) override;

    /// @brief Regenerate the wireframe from the selected entity's collider
    /// @param renderer Used to (re)allocate the vertex buffer
    /// @param registry The scene registry to read the collider/Transform from
    /// @param selected The selected entity, or std::nullopt for none (empty
    ///                 buffer - nothing is drawn unless an entity is selected)
    /// @param isVisible Nothing is drawn if the selected entity fails this;
    ///                  lets the caller honor its own editor/Play visibility toggle
    void rebuild(Aello::IRenderer& renderer, Aello::Registry& registry, std::optional<Aello::Entity> selected,
                 const std::function<bool(Aello::Entity)>& isVisible);
};

} // namespace Aello::Edit
