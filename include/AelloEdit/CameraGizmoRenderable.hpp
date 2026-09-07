/**
 * @file CameraGizmoRenderable.hpp
 * @author Shodan
 * @brief Wireframe + selection-fill editor gizmos for ECS camera entities - a
 *        frustum for perspective cameras, a view box for orthographic ones, plus
 *        a small camera body
 * @version 0.1
 * @date 2026-09-03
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

/// @brief Camera frustum and view-box gizmos for all camera entities.
class RCameraGizmos : public Aello::IRenderable {
private:
    Aello::ResolvedPipelineDesc mLinePipelineDesc;
    Aello::ResolvedPipelineDesc mFillPipelineDesc;
    Aello::IPipeline* mLinePipeline = nullptr;
    Aello::IPipeline* mFillPipeline = nullptr;
    std::unique_ptr<Aello::VertexBuffer> mLineBuffer;
    std::unique_ptr<Aello::VertexBuffer> mFillBuffer;
    uint32_t mLineVertexCount = 0;
    uint32_t mFillVertexCount = 0;

public:
    /// @param linePipelineDesc LineList gizmo pipeline for wireframes
    /// @param fillPipelineDesc TriangleList alpha-blend pipeline for fills
    RCameraGizmos(const Aello::ResolvedPipelineDesc& linePipelineDesc,
                  const Aello::ResolvedPipelineDesc& fillPipelineDesc)
        : mLinePipelineDesc(linePipelineDesc), mFillPipelineDesc(fillPipelineDesc) {}

    void onInit(Aello::IRenderer& renderer) override;

    /// @brief Submit wireframe and fill draw commands.
    void collectDrawCommands(std::vector<Aello::DrawCommand>& out) const override;

    void onDestroy(Aello::IRenderer& renderer) override;

    /// @brief Regenerate gizmo geometry from the scene's camera components.
    /// @param renderer Used to allocate vertex buffers
    /// @param registry Scene registry with camera components
    /// @param selected Selected entity. Its camera draws highlighted with fill.
    /// @param aspectRatio Viewport aspect ratio for the frustum
    /// @param isVisible Visibility predicate per camera entity
    void rebuild(Aello::IRenderer& renderer, Aello::Registry& registry, std::optional<Aello::Entity> selected,
                 float aspectRatio, const std::function<bool(Aello::Entity)>& isVisible);
};

} // namespace Aello::Edit
