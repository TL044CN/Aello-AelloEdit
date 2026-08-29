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

#include <Aello/ECS/Entity.hpp>
#include <Aello/ECS/Registry.hpp>
#include <Aello/Renderer/ILayer.hpp>
#include <Aello/Resource/Resource_fwd.hpp>
#include <Aello/World/IWorldAsset.hpp>

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace Aello {

class ICamera;
class OrbitCameraController;
class IRenderTarget;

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

    std::shared_ptr<IRenderTarget> mRenderTarget;
    std::shared_ptr<ICamera> mCamera;
    OrbitCameraController* mOrbitController = nullptr; ///< Non-owning - owned by ILayer::mCameraController

    /// @brief The actual open-world logic, run once it's safe to (see this
    ///        class's own doc comment on mPendingOpenPath)
    void applyOpenWorld(const std::filesystem::path& path, IRenderer& renderer);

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
    /// @param prefabPath The .entity.xml file to place
    /// @param renderer Used to initialize the new entity's mesh renderable's
    ///                 GPU resources, if it has one
    /// @return The newly-created entity
    /// @throws Exceptions::AssetException if prefabPath can't be loaded
    Entity placePrefab(const std::filesystem::path& prefabPath, IRenderer& renderer);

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

    /// @brief Get the orbit camera controller driving this layer's one viewport
    ///        camera - for ViewportPanel to forward drag/scroll input into
    ///        directly, same pattern as Aello_GUI::PreviewWindow
    OrbitCameraController& getOrbitController() const {
        return *mOrbitController;
    }
};

} // namespace Aello::Edit
