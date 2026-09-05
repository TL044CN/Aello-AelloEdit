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

/// @brief A small axis-colored cube (+X red, -X dark red, +Y green, -Y dark
///        green, +Z blue, -Z dark blue) kept at a fixed offset from the
///        camera - not the World, not an ECS entity - so it always appears
///        in roughly the same screen-space spot (the viewport's upper-right
///        corner) while its own world-space rotation stays fixed/identity,
///        which is what makes it *appear* to counter-rotate with the camera
///        as it orbits: correctly showing "which way is which" without any
///        rotation logic of its own - see updatePlacement()'s own doc comment
/// @ingroup cpp_api
class RGizmoCube : public IRenderable {
private:
    std::unique_ptr<Aello::VertexBuffer> mVertexBuffer;
    Aello::ResolvedPipelineDesc mPipelineDesc;
    float mSize;
    glm::mat4 mWorldMatrix{1.0f};

public:
    /// @param pipelineDesc The gizmo's own pipeline (built for the same
    ///                     offscreen target the viewport itself renders into)
    /// @param size World-space edge length of the cube
    RGizmoCube(const Aello::ResolvedPipelineDesc& pipelineDesc, float size)
        : mPipelineDesc(pipelineDesc), mSize(size) {}

    void onInit(Aello::IRenderer& renderer) override;
    void onRender(Aello::IPipeline& pipeline) override;
    void onDestroy(Aello::IRenderer& renderer) override;

    /// @brief Reposition (never reorient - see this class's own doc comment)
    ///        this cube at a fixed offset from `camera`'s current
    ///        position/right/up/forward - call once per frame, before
    ///        onRender(), so it tracks the camera as it orbits/pans/zooms
    /// @param camera The viewport's own camera - its current projection
    ///                matrix is used to keep the offset within the visible
    ///                frustum regardless of FOV/aspect, see updatePlacement()'s
    ///                own doc comment
    void updatePlacement(const Aello::ICamera& camera);

    /// @brief Get this cube's current world-space position (its translation
    ///        only - orientation is always identity, see this class's own doc
    ///        comment) - for a caller (e.g. ViewportPanel) computing where to
    ///        draw each face's axis-name label
    glm::vec3 getPosition() const {
        return glm::vec3(mWorldMatrix[3]);
    }

    /// @brief Get this cube's world-space edge length
    float getSize() const {
        return mSize;
    }
};

} // namespace Aello::Edit
