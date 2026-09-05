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

/// @brief The camera gizmos for every camera entity in the scene, rebuilt (see
///        rebuild()) when the camera set, the selection or the viewport aspect
///        changes. Rendered directly in SceneViewportLayer::onShadowPass(),
///        outside the RenderableRef path - never an ECS entity, never saved.
/// @details Two vertex buffers: an always-drawn LineList wireframe (frustum /
///          view box / camera body, dimmed unless selected) sharing the light-
///          gizmo pipeline, and a TriangleList translucent fill of the selected
///          camera's volume on a separate alpha-blend pipeline.
/// @ingroup cpp_api
class RCameraGizmos : public Aello::IRenderable {
private:
    Aello::ResolvedPipelineDesc mLinePipelineDesc;
    Aello::ResolvedPipelineDesc mFillPipelineDesc;
    std::unique_ptr<Aello::VertexBuffer> mLineBuffer;
    std::unique_ptr<Aello::VertexBuffer> mFillBuffer;
    uint32_t mLineVertexCount = 0;
    uint32_t mFillVertexCount = 0;

public:
    /// @param linePipelineDesc The LineList gizmo pipeline (shared with RLightGizmos)
    /// @param fillPipelineDesc The TriangleList alpha-blend pipeline for the fill
    RCameraGizmos(const Aello::ResolvedPipelineDesc& linePipelineDesc,
                  const Aello::ResolvedPipelineDesc& fillPipelineDesc)
        : mLinePipelineDesc(linePipelineDesc), mFillPipelineDesc(fillPipelineDesc) {}

    void onInit(Aello::IRenderer& renderer) override;
    void onRender(Aello::IPipeline& linePipeline) override;
    void onDestroy(Aello::IRenderer& renderer) override;

    /// @brief Draw the selected camera's translucent volume fill
    /// @param fillPipeline The alpha-blend fill pipeline, already bound by the caller
    void renderFill(Aello::IPipeline& fillPipeline);

    /// @brief Regenerate the gizmo geometry from the registry's current camera
    ///        components (pose from each camera's Transform, aspect from the caller)
    /// @param renderer Used to (re)allocate the vertex buffers
    /// @param registry The scene registry to read camera components from
    /// @param selected The selected entity - its camera draws highlighted and
    ///                 gets the translucent fill; std::nullopt for none
    /// @param aspectRatio The viewport width / height the frustum is shaped for
    /// @param isVisible A camera entity is skipped entirely (no frustum drawn)
    ///                  when this returns false; lets the caller honor its own
    ///                  editor/Play visibility toggle
    void rebuild(Aello::IRenderer& renderer, Aello::Registry& registry, std::optional<Aello::Entity> selected,
                 float aspectRatio, const std::function<bool(Aello::Entity)>& isVisible);
};

} // namespace Aello::Edit
