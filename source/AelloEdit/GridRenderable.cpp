/**
 * @file GridRenderable.cpp
 * @author Shodan
 * @brief Implementation of RGrid
 * @version 0.1
 * @date 2026-08-30
 *
 * @copyright Copyright (c) 2026
 *
 */
#include "AelloEdit/GridRenderable.hpp"

#include <Aello/Core/Exceptions.hpp>
#include <Aello/Renderer/IPipeline.hpp>
#include <Aello/Renderer/IRenderer.hpp>

namespace Aello::Edit {

void RGrid::onInit(IRenderer& renderer) {
    auto pipeline = renderer.getPipeline(mPipelineDesc);
    if (not pipeline) {
        throw Exceptions::RendererException("RGrid: pipeline not found " + std::to_string(mPipelineDesc.get().hash()));
    }
    mPipeline = pipeline.get();

    mVertexBuffer = pipeline->createVertexBuffer(6, BufferUsage::Static);
    if (not mVertexBuffer) {
        throw Exceptions::PipelineException("RGrid: failed to create vertex buffer");
    }

    float half = mSize * 0.5f;
    glm::vec3 corners[6] = {
        {-half, 0.0f, -half}, {-half, 0.0f, half}, {half, 0.0f, half},
        {-half, 0.0f, -half}, {half, 0.0f, half},  {half, 0.0f, -half},
    };

    for (const glm::vec3& corner : corners) {
        auto element = mVertexBuffer->createElement();
        element.setName("input.position", corner);
    }

    pipeline->uploadVertexBuffer(mVertexBuffer);
}

void RGrid::collectDrawCommands(std::vector<DrawCommand>& out) const {
    if (not mVertexBuffer) return;
    DrawCommand command;
    command.pipeline = mPipeline;
    command.vertexBuffer = mVertexBuffer.get();
    command.worldMatrix = mWorldMatrix;
    out.push_back(std::move(command));
}

void RGrid::onDestroy(IRenderer& renderer) {
    if (not mVertexBuffer) return;
    if (auto pipeline = renderer.getPipeline(mPipelineDesc)) pipeline->destroyVertexBuffer(mVertexBuffer);
}

} // namespace Aello::Edit
