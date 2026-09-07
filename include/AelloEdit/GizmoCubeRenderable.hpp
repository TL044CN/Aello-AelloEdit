/**
 * @file GizmoCubeRenderable.hpp
 * @author Shodan
 * @brief A small orientation-indicator cube, fixed to the viewport's corner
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

namespace Aello {

class ICamera;

} // namespace Aello

namespace Aello::Edit {

/// @brief Axis-colored orientation cube, fixed to the viewport corner.
/// @note Position updates with the camera but rotation stays at identity.
class RGizmoCube : public IRenderable {
private:
    std::unique_ptr<Aello::VertexBuffer> mVertexBuffer;
    Aello::IPipeline* mPipeline = nullptr;
    Aello::ResolvedPipelineDesc mPipelineDesc;
    float mSize;
    glm::mat4 mWorldMatrix{1.0f};

public:
    /// @param pipelineDesc Gizmo pipeline for the same target as the viewport
    /// @param size World-space edge length
    RGizmoCube(const Aello::ResolvedPipelineDesc& pipelineDesc, float size)
        : mPipelineDesc(pipelineDesc), mSize(size) {}

    void onInit(Aello::IRenderer& renderer) override;
    void collectDrawCommands(std::vector<Aello::DrawCommand>& out) const override;
    void onDestroy(Aello::IRenderer& renderer) override;

    /// @brief Reposition the cube to track the camera.
    /// @note Call once per frame before rendering.
    void updatePlacement(const Aello::ICamera& camera);

    /// @brief Get the cube's world-space position.
    glm::vec3 getPosition() const {
        return glm::vec3(mWorldMatrix[3]);
    }

    /// @brief Get the cube's world-space edge length.
    float getSize() const {
        return mSize;
    }
};

} // namespace Aello::Edit
