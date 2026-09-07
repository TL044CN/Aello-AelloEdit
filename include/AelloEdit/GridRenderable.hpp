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

/// @brief Flat reference grid plane for the viewport.
class RGrid : public IRenderable {
private:
    std::unique_ptr<Aello::VertexBuffer> mVertexBuffer;
    Aello::IPipeline* mPipeline = nullptr;
    Aello::ResolvedPipelineDesc mPipelineDesc;
    float mSize;
    glm::mat4 mWorldMatrix{1.0f};

public:
    /// @param pipelineDesc Grid pipeline for the same target as the viewport
    /// @param size World-space edge length of the grid
    RGrid(const Aello::ResolvedPipelineDesc& pipelineDesc, float size) : mPipelineDesc(pipelineDesc), mSize(size) {}

    void onInit(Aello::IRenderer& renderer) override;
    void collectDrawCommands(std::vector<Aello::DrawCommand>& out) const override;
    void onDestroy(Aello::IRenderer& renderer) override;
};

} // namespace Aello::Edit
