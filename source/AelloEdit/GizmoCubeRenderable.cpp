/**
 * @file GizmoCubeRenderable.cpp
 * @author Shodan
 * @brief Implementation of RGizmoCube
 * @version 0.1
 * @date 2026-08-30
 *
 * @copyright Copyright (c) 2026
 *
 */
#include "AelloEdit/GizmoCubeRenderable.hpp"

#include <Aello/Camera/ICamera.hpp>
#include <Aello/Core/Exceptions.hpp>
#include <Aello/Renderer/IPipeline.hpp>
#include <Aello/Renderer/IRenderer.hpp>

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>

namespace Aello::Edit {

namespace {

/// @brief One cube face's four corners (CCW when viewed from outside, along
///        -normal) plus its own flat color
struct Face {
    glm::vec3 right;  ///< The face's right direction (CCW from normal)
    glm::vec3 up;     ///< The face's up direction (CCW from normal)
    glm::vec3 normal; ///< The face's outward normal direction
    glm::vec3 color;  ///< The face's flat color (RGB, 0.0-1.0)
};

const Face cFaces[6] = {
    {{0.0f, 0.0f, -1.0f}, {0.0f, 1.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, {0.9f, 0.15f, 0.15f}},
    {{0.0f, 0.0f, 1.0f}, {0.0f, 1.0f, 0.0f}, {-1.0f, 0.0f, 0.0f}, {0.45f, 0.05f, 0.05f}},
    {{-1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, {0.0f, 1.0f, 0.0f}, {0.2f, 0.8f, 0.2f}},
    {{1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, {0.0f, -1.0f, 0.0f}, {0.1f, 0.4f, 0.1f}},
    {{1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, {0.2f, 0.4f, 0.9f}},
    {{-1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, -1.0f}, {0.1f, 0.2f, 0.45f}},
};

} // namespace

void RGizmoCube::onInit(IRenderer& renderer) {
    auto pipeline = renderer.getPipeline(mPipelineDesc);
    if (not pipeline) {
        throw Exceptions::RendererException("RGizmoCube: pipeline not found " +
                                            std::to_string(mPipelineDesc.get().hash()));
    }
    mPipeline = pipeline.get();

    mVertexBuffer = pipeline->createVertexBuffer(36, BufferUsage::Static);
    if (not mVertexBuffer) {
        throw Exceptions::PipelineException("RGizmoCube: failed to create vertex buffer");
    }

    float half = mSize * 0.5f;
    for (const Face& face : cFaces) {
        glm::vec3 bottomLeft = face.normal * half - face.right * half - face.up * half;
        glm::vec3 bottomRight = face.normal * half + face.right * half - face.up * half;
        glm::vec3 topRight = face.normal * half + face.right * half + face.up * half;
        glm::vec3 topLeft = face.normal * half - face.right * half + face.up * half;

        glm::vec3 triangle[6] = {bottomLeft, bottomRight, topRight, bottomLeft, topRight, topLeft};
        for (const glm::vec3& position : triangle) {
            auto element = mVertexBuffer->createElement();
            element.setName("input.position", position);
            element.setName("input.color", face.color);
        }
    }

    pipeline->uploadVertexBuffer(mVertexBuffer);
}

void RGizmoCube::collectDrawCommands(std::vector<DrawCommand>& out) const {
    if (not mVertexBuffer) return;
    DrawCommand command;
    command.pipeline = mPipeline;
    command.vertexBuffer = mVertexBuffer.get();
    command.worldMatrix = mWorldMatrix;
    out.push_back(std::move(command));
}

void RGizmoCube::onDestroy(IRenderer& renderer) {
    if (not mVertexBuffer) return;
    if (auto pipeline = renderer.getPipeline(mPipelineDesc)) pipeline->destroyVertexBuffer(mVertexBuffer);
}

void RGizmoCube::updatePlacement(const ICamera& camera) {
    constexpr float ceForwardOffset = 3.0f;
    constexpr float ceCornerFraction = 0.65f;

    const glm::mat4& proj = camera.getProjectionMatrix();
    float halfWidth = ceForwardOffset / std::abs(proj[0][0]);
    float halfHeight = ceForwardOffset / std::abs(proj[1][1]);

    glm::vec3 position = camera.getPosition() + camera.getForward() * ceForwardOffset +
                         camera.getRight() * (halfWidth * ceCornerFraction) +
                         camera.getUp() * (halfHeight * ceCornerFraction);

    mWorldMatrix = glm::translate(glm::mat4(1.0f), position);
}

} // namespace Aello::Edit
