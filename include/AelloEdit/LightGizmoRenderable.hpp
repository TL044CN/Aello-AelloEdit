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

/// @brief Wireframe gizmos for all light entities in the scene.
class RLightGizmos : public Aello::IRenderable {
private:
    Aello::ResolvedPipelineDesc mPipelineDesc;
    Aello::IPipeline* mPipeline = nullptr;
    std::unique_ptr<Aello::VertexBuffer> mVertexBuffer;
    uint32_t mVertexCount = 0;

public:
    /// @param pipelineDesc LineList gizmo pipeline
    explicit RLightGizmos(const Aello::ResolvedPipelineDesc& pipelineDesc) : mPipelineDesc(pipelineDesc) {}

    void onInit(Aello::IRenderer& renderer) override;
    void collectDrawCommands(std::vector<Aello::DrawCommand>& out) const override;
    void onDestroy(Aello::IRenderer& renderer) override;

    /// @brief Regenerate gizmo geometry from the scene's light components.
    /// @param renderer Used to allocate the vertex buffer
    /// @param registry Scene registry with light components
    /// @param selected Selected entity, drawn highlighted. Nullptr for none.
    /// @param isVisible Visibility predicate per entity
    void rebuild(Aello::IRenderer& renderer, Aello::Registry& registry, std::optional<Aello::Entity> selected,
                 const std::function<bool(Aello::Entity)>& isVisible);
};

} // namespace Aello::Edit
