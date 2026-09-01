/**
 * @file SceneViewportLayer.hpp
 * @author Shodan
 * @brief Owns the live edited World - its Registry, its WorldData editing copy,
 *        and the offscreen render target/camera the Viewport panel displays
 * @version 0.1
 * @date 2026-08-29
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include "AelloEdit/GizmoCubeRenderable.hpp"
#include "AelloEdit/GridRenderable.hpp"
#include "AelloEdit/LightGizmoRenderable.hpp"

#include <Aello/ECS/Entity.hpp>
#include <Aello/ECS/Registry.hpp>
#include <Aello/Renderer/ILayer.hpp>
#include <Aello/Renderer/Light.hpp>
#include <Aello/Resource/Resource_fwd.hpp>
#include <Aello/World/IWorldAsset.hpp>

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace Aello {

class ICamera;
class OrbitCameraController;
class IRenderTarget;
class IPipeline;
struct SpriteComponent;
struct MeshComponent;

} // namespace Aello

namespace Aello::Edit {

/// @brief A real ILayer, pushed into Application's own layer stack (see
///        AelloEdit/source/main.cpp) - not a plain composed member - because its
///        offscreen render pass is recorded from onShadowPass(), which only ever
///        runs for layers Application::run() itself drives each frame (see
///        AelloEngine/source/Core/Application.cpp's frame loop). Never consumes
///        app-wide mouse/keyboard input (see the onCursorMove()/etc overrides'
///        own doc comments) - ViewportPanel drives getOrbitController() directly
///        from ImGui hover/drag state instead, the same pattern
///        Aello_GUI::PreviewWindow already uses for AssetPreviewLayer.
/// @details Keeps its own authoritative WorldData copy (mWorldData), edited in
///          lockstep with the live Registry by every Inspector field edit -
///          never reverse-engineered from the Registry. mLiveEntities runs
///          parallel to mWorldData.entities (same index, same order - both come
///          from the one instantiate() call in applyOpenWorld()), so
///          getPlacement() is a simple index lookup. Structural changes that
///          touch GPU resources (opening a different world) are deferred to the
///          next onUpdate() via mPendingOpenPath, mirroring
///          Aello_GUI::AssetPreviewLayer::mPendingPreview's own doc comment on
///          why: a row click arrives from ChromeLayer's onRender(), which runs
///          after this frame's onShadowPass() already recorded draw calls
///          against the currently-live entities - destroying them right there
///          would corrupt that recording. Field edits (Transform/light values)
///          need no such deferral: they're plain component data read fresh every
///          frame, not referenced by an in-flight command buffer.
class SceneViewportLayer : public ILayer {
private:
    ResourceManager& mResourceManager;
    uint32_t mWidthPx;
    uint32_t mHeightPx;

    Registry mRegistry;
    std::shared_ptr<IWorldAsset> mWorldAsset;
    WorldData mWorldData;
    std::vector<Entity> mLiveEntities; ///< Parallel to mWorldData.entities
    bool mDirty = false;

    std::optional<Entity> mSelectedEntity;
    std::optional<std::filesystem::path> mPendingOpenPath;
    std::vector<Entity> mPendingRebuilds; ///< See queueRenderableRebuild()

    std::shared_ptr<IRenderTarget> mRenderTarget;
    OrbitCameraController* mOrbitController = nullptr; ///< Non-owning - owned by ILayer::mCameraController

    /// @brief The viewport's own reference grid - built once in onAttach(),
    ///        rendered directly in onShadowPass() outside the Registry/
    ///        RenderableRef path (never an ECS entity, never saved into a
    ///        World) - see GridRenderable.hpp's own doc comment
    std::unique_ptr<RGrid> mGrid;
    std::shared_ptr<IPipeline> mGridPipeline;

    /// @brief The viewport's own orientation-indicator cube - see
    ///        GizmoCubeRenderable.hpp's own doc comment. Repositioned every
    ///        frame from the current camera in onUpdate().
    std::unique_ptr<RGizmoCube> mGizmo;
    std::shared_ptr<IPipeline> mGizmoPipeline;

    /// @brief Wireframe range/direction gizmos for the scene's light entities -
    ///        rebuilt in onUpdate() only when the light set or selection changed
    std::unique_ptr<RLightGizmos> mLightGizmos;
    std::shared_ptr<IPipeline> mLightGizmoPipeline;
    std::size_t mLightGizmoSignature = 0;

    /// @brief The actual open-world logic, run once it's safe to (see this
    ///        class's own doc comment on mPendingOpenPath)
    void applyOpenWorld(const std::filesystem::path& path, IRenderer& renderer);

    /// @brief Rebuild the light-gizmo wireframe geometry if the lights or the
    ///        selection changed since last frame
    void refreshLightGizmos(IRenderer& renderer);

    /// @brief Keep a fallback key light in place while the open world defines no
    ///        light entities of its own, so geometry isn't rendered at ambient
    ///        only. Removed as soon as the world has a real light.
    void ensureViewportLighting();

    /// @brief The actual renderable-rebuild logic, run once it's safe to - see
    ///        queueRenderableRebuild(). Dispatches to whichever of the two
    ///        renderable components `entity` carries (SpriteComponent or
    ///        MeshComponent) - a no-op for neither (e.g. a prefab-sourced
    ///        entity, not supported yet).
    void applyRenderableRebuild(Entity entity, IRenderer& renderer);
    void applySpriteRebuild(Entity entity, IRenderer& renderer, SpriteComponent& sprite);
    void applyMeshRebuild(Entity entity, IRenderer& renderer, MeshComponent& mesh);

    /// @brief Whether `candidate` (a materialPath string as stored in
    ///        EntityData/SpriteComponent, possibly relative) refers to the same
    ///        material as `changedPath` (already-resolved/absolute) - resolves
    ///        `candidate` through the same ResourceManager path rules (see
    ///        ResourceManager::setBaseDirectory()) instead of a raw string
    ///        compare, so a relative and an absolute reference to the same file
    ///        still match. A cheap cache hit if `candidate` is already loaded;
    ///        false (not thrown) if it can't be resolved/loaded at all.
    bool materialPathMatches(const std::string& candidate, const std::filesystem::path& changedPath) const;

public:
    /// @param widthPx Fixed width of the offscreen render target, in pixels
    /// @param heightPx Fixed height of the offscreen render target, in pixels
    /// @param resourceManager Used to load the opened IWorldAsset and, through
    ///                        it, every placement's own mesh/material/prefab
    ///                        assets - must outlive this layer
    SceneViewportLayer(uint32_t widthPx, uint32_t heightPx, ResourceManager& resourceManager);

    void onAttach(IRenderer& renderer) override;
    void onDetach() override;
    void onDestroy(IRenderer& renderer) override;
    /// @brief No-op - nothing is composited into the main pass, ViewportPanel
    ///        samples getRenderTarget() itself
    void onRender(IRenderer& renderer) override;
    void onShadowPass(IRenderer& renderer) override;
    void onUpdate(float deltaTime, IRenderer& renderer) override;

    /// @name Never consumed - see this class's own doc comment
    ///@{
    bool onCursorMove(const CursorEvent& event) override;
    bool onMouseButton(const MouseButtonEvent& event) override;
    bool onMouseScroll(const MouseScrollEvent& event) override;
    bool onKeyboard(const KeyboardEvent& event) override;
    ///@}

    /// @brief Queue opening `path` as the live World - applied at the next
    ///        onUpdate(), see this class's own doc comment on why
    /// @param path The *.world.xml path to open
    void openWorld(const std::filesystem::path& path);

    /// @brief Get whether a World is currently open
    bool hasWorldOpen() const {
        return mWorldAsset != nullptr;
    }

    /// @brief Get whether there are unsaved edits since the last save()/open
    bool isDirty() const {
        return mDirty;
    }

    /// @brief Mark the current World as having unsaved edits - call after any
    ///        Inspector field edit that wrote through to mWorldData
    void markSceneDirty() {
        mDirty = true;
    }

    /// @brief Write mWorldData back to disk via IWorldAsset::save() - a no-op if
    ///        no World is open
    void save();

    /// @brief Get the open World's document metadata for a panel to edit in place;
    ///        nullptr if no World is open. Call markSceneDirty() after edits.
    WorldMetadata* getWorldMetadata() {
        return mWorldAsset ? &mWorldData.metadata : nullptr;
    }

    /// @brief Get the live Registry every entity/component lives in
    Registry& getRegistry() {
        return mRegistry;
    }

    /// @brief Get every live entity, in the same order as mWorldData.entities
    const std::vector<Entity>& getEntities() const {
        return mLiveEntities;
    }

    /// @brief Get a human-readable label for a scene-tree row: an inline
    ///        entity's own name (or "Entity" if blank), or a prefab-referenced
    ///        placement's prefab filename
    std::string getEntityLabel(Entity entity) const;

    /// @brief Get the WorldEntityPlacement backing `entity`, for the Inspector to
    ///        write field edits through to
    /// @return The placement, or nullptr if `entity` isn't one of this layer's
    ///         own live entities
    WorldEntityPlacement* getPlacement(Entity entity);

    /// @brief Get whether `entity` has a RenderableRef component
    /// @details Used to gate Delete: destroyEntities() (ILayer's own helper)
    ///          only ever sweeps every renderable entity in the Registry at
    ///          once, with no single-entity variant - deleting just one
    ///          renderable entity safely needs new engine surface this class
    ///          doesn't have yet, so Delete is disabled for these (see
    ///          ScenePanel).
    bool hasRenderable(Entity entity);

    /// @brief Create a new blank entity (a Transform only, at the origin) and
    ///        add a matching inline placement to mWorldData
    /// @param name The new entity's name
    /// @return The newly-created entity
    Entity createEntity(const std::string& name);

    /// @brief Instantiate an existing .entity.xml prefab into the live scene
    ///        and add a matching prefab-referencing placement to mWorldData
    /// @details Not deferred like openWorld() - unlike opening a different
    ///          world, this only ever adds a new entity, never destroys an
    ///          existing one, so there's nothing an already-recorded command
    ///          buffer could reference that this would invalidate (see this
    ///          class's own doc comment on why openWorld() specifically needs
    ///          deferral). Mirrors IWorldAsset::instantiate()'s own prefab
    ///          branch: loads (or reuses, if already loaded) the prefab via
    ///          ResourceManager, then calls its own instantiate().
    /// @param prefabRef The prefab's asset id ("entity.<stem>") or a path to its
    ///                  .entity.xml - stored verbatim as the placement's prefab ref
    /// @param renderer Used to initialize the new entity's mesh renderable's
    ///                 GPU resources, if it has one
    /// @return The newly-created entity
    /// @throws Exceptions::AssetException if prefabRef can't be loaded
    Entity placePrefab(const std::string& prefabRef, IRenderer& renderer);

    /// @brief Push `entity`'s current live Transform into its RenderableRef's
    ///        renderable (a cheap in-place update - no pipeline/GPU-buffer
    ///        rebuild), so an Inspector Transform edit actually moves/rotates/
    ///        scales it in the viewport
    /// @details A no-op if `entity` has no RenderableRef, no Transform, or a
    ///          renderable type this doesn't know how to sync (only RMesh/
    ///          RSprite are handled today). Call after every Transform field
    ///          edit, not just once - cheap enough to call every frame while
    ///          dragging a slider, unlike queueRenderableRebuild()'s deferred
    ///          rebuild (which tears down and rebuilds GPU resources, meant
    ///          for a material/mesh reference actually changing, not a value
    ///          that moves continuously while being dragged).
    void syncTransformToRenderable(Entity entity);

    /// @brief Queue rebuilding `entity`'s RenderableRef from its current
    ///        SpriteComponent or mesh/material placement - applied at the next
    ///        onUpdate() (GPU-resource teardown/rebuild, same deferral
    ///        reasoning as openWorld())
    /// @details Call after editing a field that affects the live renderable
    ///          (a SpriteComponent's materialPath) - so the change actually
    ///          shows up in the viewport, not just in the saved file
    void queueRenderableRebuild(Entity entity);

    /// @brief Notify this layer that the asset at `path` was saved/changed -
    ///        queues a renderable rebuild for every live, non-prefab entity
    ///        whose mesh/material or SpriteComponent references it
    /// @details Call from wherever a material gets saved (e.g.
    ///          MaterialEditorPanel's Save button) so an edited material shows
    ///          up immediately on every entity using it, without reopening the
    ///          World. Prefab-sourced entities aren't matched yet - their
    ///          mesh/material references live inside the prefab's own
    ///          IEntityAsset data, not this layer's own WorldData.
    /// @param path The changed asset's path, as saved/loaded - matched by
    ///             direct string comparison against each placement's own
    ///             stored path, so both must be absolute (true of every real
    ///             UI flow in AelloEdit today) for this to find anything
    void notifyAssetChanged(const std::filesystem::path& path);

    /// @brief Destroy `entity` and remove its placement from mWorldData
    /// @details Only safe for an entity without a RenderableRef - see
    ///          hasRenderable()'s own doc comment. No-op (does nothing) if
    ///          hasRenderable(entity) is true.
    void deleteEntity(Entity entity);

    /// @brief Get the currently selected entity, if any
    std::optional<Entity> getSelectedEntity() const {
        return mSelectedEntity;
    }

    /// @brief Select `entity` for the Inspector to show
    void select(Entity entity) {
        mSelectedEntity = entity;
    }

    /// @brief Clear the current selection
    void clearSelection() {
        mSelectedEntity.reset();
    }

    /// @brief Get the render target ViewportPanel samples
    const std::shared_ptr<IRenderTarget>& getRenderTarget() const {
        return mRenderTarget;
    }

    /// @brief Get the render target's fixed width/height aspect ratio - the
    ///        render target itself has no in-place resize (see this class's
    ///        own doc comment), so ViewportPanel uses this to letterbox its
    ///        display within a dockable panel of a different aspect ratio,
    ///        rather than stretching/distorting the image to fill it
    float getAspectRatio() const {
        return static_cast<float>(mWidthPx) / static_cast<float>(mHeightPx);
    }

    /// @brief Get the orbit camera controller driving this layer's one viewport
    ///        camera - for ViewportPanel to forward drag/scroll input into
    ///        directly, same pattern as Aello_GUI::PreviewWindow
    OrbitCameraController& getOrbitController() const {
        return *mOrbitController;
    }

    /// @brief Get the camera-orientation gizmo's current world-space position
    ///        and edge length, or nullopt if it hasn't been built yet (before
    ///        onAttach()) - for ViewportPanel to project its 6 face centers
    ///        into screen space and draw axis-name labels over them
    std::optional<std::pair<glm::vec3, float>> getGizmoPlacement() const {
        if (not mGizmo) return std::nullopt;
        return std::make_pair(mGizmo->getPosition(), mGizmo->getSize());
    }
};

} // namespace Aello::Edit
