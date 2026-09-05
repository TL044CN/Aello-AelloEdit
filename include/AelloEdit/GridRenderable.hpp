/**
 * @file GridRenderable.hpp
 * @author Shodan
 * @brief A flat, alpha-blended reference grid plane for SceneViewportLayer's viewport
 * @version 0.1
 * @date 2026-08-30
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include <Aello/Renderer/IRenderable.hpp>
#include <Aello/Renderer/PipelineDesc.hpp>
#include <Aello/Renderer/VertexBuffer.hpp>

#include <glm/glm.hpp>

#include <memory>

namespace Aello::Edit {

/// @brief A flat XZ-plane quad, shaded by grid_vert/grid_frag.hlsl (see
///        AelloEdit/shaders/) to draw thin, ~90%-transparent gridlines every
///        1 world unit
/// @ingroup cpp_api
class RGrid : public IRenderable {
private:
    std::unique_ptr<Aello::VertexBuffer> mVertexBuffer;
    Aello::ResolvedPipelineDesc mPipelineDesc;
    float mSize;
    glm::mat4 mWorldMatrix{1.0f};

public:
    /// @param pipelineDesc The grid's own pipeline (built for the same
    ///                     offscreen target the viewport itself renders into)
    /// @param size World-space edge length of the (square) grid plane
    RGrid(const Aello::ResolvedPipelineDesc& pipelineDesc, float size) : mPipelineDesc(pipelineDesc), mSize(size) {}

    void onInit(Aello::IRenderer& renderer) override;
    void onRender(Aello::IPipeline& pipeline) override;
    void onDestroy(Aello::IRenderer& renderer) override;
};

} // namespace Aello::Edit
