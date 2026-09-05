/**
 * @file LightGizmoRenderable.hpp
 * @author Shodan
 * @brief Wireframe editor gizmos for ECS light entities - a radius sphere for
 *        point lights, a cone for spot lights, an arrow for directional lights
 * @version 0.1
 * @date 2026-08-30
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

/// @brief One LineList vertex buffer holding the wireframe gizmos for every light
///        in the scene, rebuilt (see rebuild()) when the light set or selection
///        changes. Rendered directly in SceneViewportLayer::onShadowPass(),
///        outside the RenderableRef path - never an ECS entity, never saved.
/// @details Reuses AelloEdit's gizmo_vert/gizmo_frag shaders (per-vertex position
///          + colour, flat unlit). The selected light draws at full colour; the
///          rest are dimmed.
/// @ingroup cpp_api
class RLightGizmos : public Aello::IRenderable {
private:
    Aello::ResolvedPipelineDesc mPipelineDesc;
    std::unique_ptr<Aello::VertexBuffer> mVertexBuffer;
    uint32_t mVertexCount = 0;

public:
    /// @param pipelineDesc The LineList gizmo pipeline this renders against
    explicit RLightGizmos(const Aello::ResolvedPipelineDesc& pipelineDesc) : mPipelineDesc(pipelineDesc) {}

    void onInit(Aello::IRenderer& renderer) override;
    void onRender(Aello::IPipeline& pipeline) override;
    void onDestroy(Aello::IRenderer& renderer) override;

    /// @brief Regenerate the gizmo line geometry from the registry's current
    ///        light components (position/direction from each light's Transform)
    /// @param renderer Used to (re)allocate the vertex buffer
    /// @param registry The scene registry to read light components from
    /// @param selected The currently selected entity, drawn highlighted (the
    ///                 others dimmed) - std::nullopt for none
    /// @param isVisible An entity's light/axis-cross gizmo is skipped entirely
    ///                  when this returns false; lets the caller honor its own
    ///                  editor/Play visibility toggle
    void rebuild(Aello::IRenderer& renderer, Aello::Registry& registry, std::optional<Aello::Entity> selected,
                 const std::function<bool(Aello::Entity)>& isVisible);
};

} // namespace Aello::Edit
