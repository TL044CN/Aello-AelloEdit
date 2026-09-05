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

#include "AelloEdit/CameraGizmoRenderable.hpp"
#include "AelloEdit/ColliderGizmoRenderable.hpp"
#include "AelloEdit/GizmoCubeRenderable.hpp"
#include "AelloEdit/GridRenderable.hpp"
#include "AelloEdit/LightGizmoRenderable.hpp"
#include "AelloEdit/PrimitiveMeshes.hpp"

#include <Aello/Audio/AudioComponentSystem.hpp>
#include <Aello/Camera/CameraControllerSystem.hpp>
#include <Aello/ECS/Entity.hpp>
#include <Aello/ECS/Registry.hpp>
#include <Aello/ECS/Transform.hpp>
#include <Aello/Renderer/ILayer.hpp>
#include <Aello/Renderer/Light.hpp>
#include <Aello/Resource/Resource_fwd.hpp>
#include <Aello/World/IWorldAsset.hpp>

#include <Aello_Physics/PhysicsWorld.hpp>

#ifdef AELLO_EDIT_HAS_SCRIPTING
#include <Aello_Script/CompositeScriptBackend.hpp>
#include <Aello_Script/Native/NativeScriptBackend.hpp>
#include <Aello_Script/ScriptComponent.hpp>
#include <Aello_Script/ScriptSystem.hpp>
#ifdef AELLO_SCRIPT_HAS_MANAGED
#include <Aello_Script/Managed/ManagedScriptBackend.hpp>
#endif
#endif

#include <glm/glm.hpp>

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace Aello::ECS {
struct SpriteComponent;
struct MeshComponent;
} // namespace Aello::ECS

namespace Aello {

using SpriteComponent = ECS::SpriteComponent;
using MeshComponent = ECS::MeshComponent;

class ICamera;
class OrbitCameraController;
class IRenderTarget;
class IPipeline;

} // namespace Aello

#ifdef AELLO_EDIT_HAS_SCRIPTING
namespace Aello::Script {
class IScriptAsset;
}
#endif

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
/// @ingroup cpp_api
class SceneViewportLayer : public ILayer {
public:
    /// @brief Stopped = editing; Playing = physics stepping; Paused = physics
    ///        frozen but the simulated state kept on screen (stop() restores it)
    enum class PlayState { Stopped, Playing, Paused };

    /// @brief In-viewport manipulator mode for the selected entity, chosen from
    ///        the toolbar. None hides the manipulator. Collider drives the box
    ///        handles on the selected entity's collider instead of its Transform.
    enum class GizmoMode { None, Translate, Rotate, Scale, Collider };

    /// @brief A viewport ray hit - the entity plus the world-space sphere it was
    ///        hit through (for drawing a hover highlight around it)
    struct PickHit {
        Entity entity;
        glm::vec3 center;
        float radius;
    };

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
    std::vector<Entity> mPendingDeletes;  ///< See deleteEntity()
    bool mPendingClose = false;           ///< See closeWorld()

    /// @brief Borrows mRegistry, so it stays valid across world reopens - lazily
    ///        emplaced on the first play().
    std::optional<Physics::PhysicsWorld> mPhysics;

    /// @brief Drives OrbitCameraController/FPSCameraController/
    ///        ThirdPersonCameraController component entities while playing;
    ///        emplaced in play(), reset in stop()/teardownOpenWorld(). Not
    ///        scripting-gated: a core engine feature, independent of whether
    ///        AelloScript is compiled in.
    std::optional<CameraControllerSystem> mCameraControllerSystem;

    /// @brief Plays AudioComponent clips while playing (playOnStart on world
    ///        load, looping voices stopped on Stop); emplaced in play(), reset
    ///        in stop()/teardownOpenWorld().
    std::optional<AudioComponentSystem> mAudioComponentSystem;
#ifdef AELLO_EDIT_HAS_SCRIPTING
    /// @brief Runs the ScriptComponent behaviors while playing - update() before
    ///        the physics step, dispatchCollisions() after. Emplaced in play(),
    ///        reset in stop()/teardownOpenWorld(). Borrows mRegistry + the backend.
    /// @details The composite backend serves both C# scripts (from the open
    ///          project's built assembly, via setScriptAsset()) and the native
    ///          builtins (Spin/Bob/WasdMove). Member-init order matters: the
    ///          composite references the two backends declared above it.
    Script::NativeScriptBackend mNativeScriptBackend;
#ifdef AELLO_SCRIPT_HAS_MANAGED
    Script::ManagedScriptBackend mManagedScriptBackend;
    Script::CompositeScriptBackend mScriptBackend{&mManagedScriptBackend, mNativeScriptBackend};
#else
    Script::CompositeScriptBackend mScriptBackend{nullptr, mNativeScriptBackend};
#endif
    std::optional<Script::ScriptSystem> mScriptSystem;
#endif
    PlayState mPlayState = PlayState::Stopped;
    GizmoMode mGizmoMode = GizmoMode::Translate;

    /// @brief Set by stop(); handled in onUpdate() where a renderer is in scope
    ///        (like mPendingClose). Leaving Play tears every live entity down
    ///        and re-instantiates the world from mWorldData, so a script's
    ///        Play-mode spawns/destroys and physics all reset to the authored
    ///        state.
    bool mPendingStop = false;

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

    /// @brief Wireframe collider gizmo for the selected entity only - rebuilt in
    ///        onUpdate() when the selection or that entity's collider/Transform
    ///        changed. Shares mLightGizmoPipeline (both LineList gizmo geometry).
    std::unique_ptr<RColliderGizmos> mColliderGizmos;
    std::size_t mColliderGizmoSignature = 0;

    /// @brief Frustum / view-box gizmos for the scene's camera entities - rebuilt
    ///        in onUpdate() when the camera set, the selection or the viewport
    ///        aspect changed. Wireframe shares mLightGizmoPipeline; the selected
    ///        camera's translucent volume fill uses mCameraGizmoFillPipeline.
    std::unique_ptr<RCameraGizmos> mCameraGizmos;
    std::shared_ptr<IPipeline> mCameraGizmoFillPipeline;
    std::size_t mCameraGizmoSignature = 0;

    /// @brief The actual open-world logic, run once it's safe to (see this
    ///        class's own doc comment on mPendingOpenPath)
    void applyOpenWorld(const std::filesystem::path& path, IRenderer& renderer);

    /// @brief Destroy every live entity, drop the world asset/data, clear the
    ///        selection - a no-op if no world is open. Shared by applyOpenWorld()
    ///        (before opening a different world) and the deferred closeWorld().
    void teardownOpenWorld(IRenderer& renderer);

    /// @brief Rebuild the light-gizmo wireframe geometry if the lights or the
    ///        selection changed since last frame
    /// @param renderer The renderer to (re)allocate the gizmo vertex buffer against
    void refreshLightGizmos(IRenderer& renderer);

    /// @brief Rebuild the collider-gizmo wireframe if the selection or the
    ///        selected entity's collider/Transform changed since last frame
    /// @param renderer The renderer to (re)allocate the gizmo vertex buffer against
    void refreshColliderGizmos(IRenderer& renderer);

    /// @brief Rebuild the camera-gizmo geometry if the camera set, the selection
    ///        or the viewport aspect ratio changed since last frame
    /// @param renderer The renderer to (re)allocate the gizmo vertex buffers against
    void refreshCameraGizmos(IRenderer& renderer);

    /// @brief Write every reflected component on `entity` back into its inline
    ///        placement and mark the scene dirty - the persistence half of an
    ///        Inspector/gizmo collider edit (mirrors convertToPrefab()'s loop)
    void persistComponents(Entity entity);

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

    /// @brief The actual entity-delete logic, run once it's safe to - see
    ///        deleteEntity(). Tears down the entity's RenderableRef (if any)
    ///        before destroying it and dropping its placement from mWorldData.
    void applyEntityDelete(Entity entity, IRenderer& renderer);

    /// @brief Destroy a live entity mid-Play (a script asked for it): renderable
    ///        teardown + registry destroy + drop from mLiveEntities, but leaves
    ///        mWorldData untouched. Unlike applyEntityDelete, this is a
    ///        simulation event, not an authoring edit.
    void despawnLiveEntity(Entity entity, IRenderer& renderer);

    /// @brief Retint an entity's live renderable (RSprite/RMesh) mid-Play, a
    ///        script's SceneCommands::requestTint drained. Play-only, never
    ///        touches mWorldData; Stop re-instantiates the authored look.
    void applyRenderTint(Entity entity, const glm::vec3& color);
    void applyRenderMaterialFrame(Entity entity, int index);

    /// @brief Leave Play mode: tear every live entity down and re-instantiate
    ///        the world from mWorldData, plus the system shutdowns and camera
    ///        restore stop() needs. Deferred through mPendingStop so a renderer
    ///        is in scope.
    void resetWorldToAuthored(IRenderer& renderer);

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

    /// @brief Queue closing the currently-open World (tear down its entities,
    ///        leave the viewport empty) - applied at the next onUpdate(), same
    ///        deferral reasoning as openWorld(). A no-op if no World is open.
    void closeWorld();

    /// @brief Get whether a World is currently open
    bool hasWorldOpen() const {
        return mWorldAsset != nullptr;
    }

#ifdef AELLO_EDIT_HAS_SCRIPTING
    /// @brief Point the C# script backend at the open project's built assembly
    /// @param asset The project's IScriptAsset (nullptr to clear); its
    ///        assemblyPath() is loaded on the next Play. No-op when the CoreCLR
    ///        backend isn't compiled in.
    void setScriptAsset(std::shared_ptr<Script::IScriptAsset> asset);

    /// @brief Every behavior name selectable in the Inspector - native builtins
    ///        plus any the loaded C# assembly exposes
    /// @return The names
    std::vector<std::string> scriptBehaviorNames() const;

    /// @brief A behavior's [Parameter] fields, for the Inspector's per-script
    ///        property editor
    /// @param behaviorName A name from scriptBehaviorNames()
    /// @return The descriptors, empty for a native behavior or when the
    ///         CoreCLR backend isn't compiled in
    std::vector<Script::PropertyDescriptor> scriptPropertyDescriptors(const std::string& behaviorName) const;
#endif

    /// @brief Get the path of the currently-open World file, or nullopt if none
    std::optional<std::filesystem::path> getOpenWorldPath() const {
        if (not mWorldAsset) return std::nullopt;
        return mWorldAsset->getPath();
    }

    /// @brief Get the current play state
    PlayState getPlayState() const {
        return mPlayState;
    }

    /// @brief Get whether physics is running or paused (i.e. not Stopped)
    bool isPlaying() const {
        return mPlayState != PlayState::Stopped;
    }

    /// @brief Get whether editor-only visual aids (grid, gizmos, wireframes,
    ///        transform manipulators, nav cube) should be drawn
    /// @note True only when fully Stopped, so Play and Pause both show the
    ///       clean running scene.
    bool showEditorAids() const {
        return mPlayState == PlayState::Stopped;
    }

    /// @brief Start (or resume from Paused) stepping physics. From Stopped this
    ///        snapshots every live entity's Transform + RigidBody velocity and
    ///        starts stepping with the World's gravity each onUpdate(). No-op if
    ///        already Playing or no World is open.
    /// @details Simulated results are never written back to mWorldData / disk -
    ///          stop() is what makes the edited scene authoritative again.
    void play();

    /// @brief Freeze physics stepping but keep the simulated state on screen -
    ///        no snapshot, no restore. No-op unless currently Playing.
    void pause();

    /// @brief Return to Stopped, restoring the pre-play snapshot. No-op if
    ///        already Stopped.
    void stop();

    /// @brief Get the in-viewport manipulator mode for the selected entity
    GizmoMode getGizmoMode() const {
        return mGizmoMode;
    }

    /// @brief Set the in-viewport manipulator mode
    void setGizmoMode(GizmoMode mode) {
        mGizmoMode = mode;
    }

    /// @brief Ray-cast a viewport point against every live entity's bounding
    ///        sphere (renderable's own, or a small fixed radius at the Transform
    ///        for marker-only entities) and return the nearest hit
    /// @param ndcX,ndcY The viewport point in normalized device coords, matching
    ///                  ViewportPanel's own image-rect mapping (x right, y down,
    ///                  both in [-1,1])
    std::optional<PickHit> pickEntityAtNdc(float ndcX, float ndcY);

    /// @brief Get the GL-style (no Vulkan Y-flip, no 0..1 depth) projection for
    ///        the viewport camera - what ImGuizmo needs. nullopt before onAttach().
    std::optional<glm::mat4> getGizmoGlProjection(float imageAspect) const;

    /// @brief Mirror `entity`'s live Transform into its placement, mark the
    ///        scene dirty, and re-sync its renderable + lights - the write-back
    ///        path shared by the Inspector and the viewport gizmo
    void applyTransformEdit(Entity entity);

    /// @brief Persist a collider edit (halfExtents/radius/offset) on `entity`
    ///        into its placement - the write-back path shared by the Inspector's
    ///        collider fields and the viewport collider-box gizmo. A no-op for a
    ///        prefab-sourced placement.
    void applyColliderEdit(Entity entity);

    /// @brief Auto-size `entity`'s box/sphere collider (halfExtents/radius +
    ///        offset) to tightly wrap its MeshComponent mesh, in the mesh's local
    ///        bounds scaled by the entity's Transform scale. A no-op if the
    ///        entity has no mesh or no box/sphere collider. Persists the result.
    void fitColliderToMesh(Entity entity);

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
    bool hasRenderable(Entity entity);

    /// @brief Whether `entity`'s renderable should be drawn in the viewport right now
    /// @details Honours its placement's editorHidden / playHidden flags (see the
    ///          Scene panel's per-entity visibility toggles) against the current
    ///          play state. Entities with no placement are always visible.
    /// @param entity The entity to test
    /// @return True if the entity's renderable should be drawn this frame
    bool isEntityViewportVisible(Entity entity);

    /// @brief Create a new blank entity (a Transform only, at the origin) and
    ///        add a matching inline placement to mWorldData
    /// @param name The new entity's name
    /// @return The newly-created entity
    Entity createEntity(const std::string& name);

    /// @brief Spawn a physics-ready primitive entity: a generated mesh
    ///        (<project>/models/<kind>.obj, written once) + a shared starter
    ///        material + a Transform + a collider (Plane = static ground;
    ///        Cube/Sphere = a dynamic RigidBody above the origin). The caller
    ///        should refresh the Resources browser afterwards.
    /// @param kind Plane, Cube, or Sphere - see PrimitiveMeshes.hpp
    /// @param planeAxis Which world plane a Plane lies in (ignored for Cube/Sphere)
    /// @return The newly-created entity
    Entity addPrimitive(PrimitiveKind kind, PlaneAxis planeAxis = PlaneAxis::XZ);

    /// @brief Spawn an entity with a MeshRenderable bound to `meshRef` (a
    ///        canonical `$mesh.x` / `%path` reference) plus a Transform at the
    ///        origin. Used by the Resources browser's "Import Model" flow. The
    ///        caller should refresh the browser afterwards.
    /// @param meshRef The mesh asset reference
    /// @param name The entity's name
    /// @return The newly-created entity
    Entity addMeshEntity(const std::string& meshRef, const std::string& name);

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

    /// @brief Queue destroying `entity` and removing its placement from
    ///        mWorldData - applied at the next onUpdate() (its RenderableRef,
    ///        if any, is torn down there under a renderer.waitIdle(), same
    ///        deferral reasoning as openWorld())
    void deleteEntity(Entity entity);

    /// @brief Write `entity`'s inline body out as a standalone .entity.xml
    ///        prefab under <project>/entities/ and rewrite its placement to
    ///        reference it (current Transform becomes the transformOverride)
    /// @details The live entity and its RenderableRef are left untouched - the
    ///          data is identical, only the WorldEntityPlacement and a new file
    ///          on disk change, so no GPU rebuild or deferral is needed. The
    ///          caller should refresh the resource browser afterward so the new
    ///          prefab shows up.
    /// @param entity The entity whose placement to convert
    /// @param prefabName The prefab's name / file stem (a trailing
    ///                   ".entity.xml" is stripped)
    /// @return true on success; false if `entity` isn't a live inline
    ///         placement or the file couldn't be written
    bool convertToPrefab(Entity entity, const std::string& prefabName);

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
