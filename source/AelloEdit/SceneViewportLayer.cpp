/**
 * @file SceneViewportLayer.cpp
 * @author Shodan
 * @brief Owns the live edited World - its Registry, its WorldData editing copy,
 *        and the offscreen render target/camera the Viewport panel displays
 * @version 0.1
 * @date 2026-08-29
 *
 * @copyright Copyright (c) 2026
 *
 */
#include "AelloEdit/SceneViewportLayer.hpp"

#include <Aello/Camera/OrbitCameraController.hpp>
#include <Aello/ECS/Transform.hpp>
#include <Aello/Platform/Vulkan/VulkanPerspectiveCamera.hpp>
#include <Aello/Renderer/IRenderTarget.hpp>
#include <Aello/Renderer/IRenderer.hpp>
#include <Aello/Renderer/RenderableRef.hpp>
#include <Aello/Resource/ResourceManager.hpp>
#include <Aello/World/IEntityAsset.hpp>

#include <glm/glm.hpp>

namespace Aello::Edit {

SceneViewportLayer::SceneViewportLayer(uint32_t widthPx, uint32_t heightPx, ResourceManager& resourceManager)
    : mResourceManager(resourceManager), mWidthPx(widthPx), mHeightPx(heightPx) {}

void SceneViewportLayer::onAttach(IRenderer& renderer) {
    mRenderTarget = renderer.createColorRenderTarget(mWidthPx, mHeightPx, glm::vec4(0.05f, 0.05f, 0.07f, 1.0f));

    float aspect = static_cast<float>(mWidthPx) / static_cast<float>(mHeightPx);
    auto camera = std::make_shared<VulkanPerspectiveCamera>(50.0f, aspect, 0.05f, 200.0f);
    mCamera = camera;

    auto controller = std::make_unique<OrbitCameraController>(camera, glm::vec3(0.0f), 8.0f, 0.0f, glm::radians(20.0f));
    mOrbitController = controller.get();
    setCameraController(std::move(controller));
}

void SceneViewportLayer::onDetach() {}

void SceneViewportLayer::onDestroy(IRenderer& renderer) {
    if (hasWorldOpen()) destroyEntities(mRegistry, renderer);
}

void SceneViewportLayer::onRender(IRenderer& /*renderer*/) {}

void SceneViewportLayer::onShadowPass(IRenderer& renderer) {
    if (not mRenderTarget) return;
    renderer.beginOffscreenPass(*mRenderTarget);
    if (hasWorldOpen()) renderEntities(mRegistry, renderer);
    renderer.endOffscreenPass();
}

void SceneViewportLayer::onUpdate(float deltaTime, IRenderer& renderer) {
    if (mPendingOpenPath) {
        std::filesystem::path path = std::move(*mPendingOpenPath);
        mPendingOpenPath.reset();
        applyOpenWorld(path, renderer);
    }

    updateCameraController(deltaTime);

    if (hasWorldOpen()) {
        updateLightsFromRegistry(mRegistry);
        updateEntities(mRegistry, deltaTime);
    }
}

bool SceneViewportLayer::onCursorMove(const CursorEvent& /*event*/) {
    return false;
}

bool SceneViewportLayer::onMouseButton(const MouseButtonEvent& /*event*/) {
    return false;
}

bool SceneViewportLayer::onMouseScroll(const MouseScrollEvent& /*event*/) {
    return false;
}

bool SceneViewportLayer::onKeyboard(const KeyboardEvent& /*event*/) {
    return false;
}

void SceneViewportLayer::openWorld(const std::filesystem::path& path) {
    mPendingOpenPath = path;
}

void SceneViewportLayer::applyOpenWorld(const std::filesystem::path& path, IRenderer& renderer) {
    if (hasWorldOpen()) {
        destroyEntities(mRegistry, renderer);
        for (Entity entity : mLiveEntities) {
            if (mRegistry.isValid(entity)) mRegistry.destroy(entity);
        }
        mLiveEntities.clear();
        mWorldData = WorldData{};
        mWorldAsset.reset();
        clearSelection();
    }

    mWorldAsset = mResourceManager.load<IWorldAsset>(path);
    mWorldData = *mWorldAsset->getData();
    mLiveEntities = mWorldAsset->instantiate(mRegistry, renderer);
    mDirty = false;
    markLightsDirty();
}

void SceneViewportLayer::save() {
    if (not mWorldAsset) return;
    mWorldAsset->save(mWorldData);
    mDirty = false;
}

std::string SceneViewportLayer::getEntityLabel(Entity entity) const {
    for (std::size_t i = 0; i < mLiveEntities.size(); ++i) {
        if (mLiveEntities[i] != entity) continue;
        const WorldEntityPlacement& placement = mWorldData.entities[i];
        if (placement.prefabPath) return std::filesystem::path(*placement.prefabPath).filename().string();
        return placement.inlineEntity.name.empty() ? "Entity" : placement.inlineEntity.name;
    }
    return "Entity";
}

WorldEntityPlacement* SceneViewportLayer::getPlacement(Entity entity) {
    for (std::size_t i = 0; i < mLiveEntities.size(); ++i) {
        if (mLiveEntities[i] == entity) return &mWorldData.entities[i];
    }
    return nullptr;
}

bool SceneViewportLayer::hasRenderable(Entity entity) {
    return mRegistry.tryGet<RenderableRef>(entity) != nullptr;
}

Entity SceneViewportLayer::createEntity(const std::string& name) {
    Entity entity = mRegistry.create();
    mRegistry.emplace<Transform>(entity, Transform{});

    WorldEntityPlacement placement;
    placement.inlineEntity.name = name;
    placement.inlineEntity.transform = Transform{};
    mWorldData.entities.push_back(std::move(placement));
    mLiveEntities.push_back(entity);
    markSceneDirty();
    return entity;
}

Entity SceneViewportLayer::placePrefab(const std::filesystem::path& prefabPath, IRenderer& renderer) {
    auto prefab = mResourceManager.load<IEntityAsset>(prefabPath);
    Entity entity = prefab->instantiate(mRegistry, renderer);

    WorldEntityPlacement placement;
    placement.prefabPath = prefabPath.string();
    mWorldData.entities.push_back(std::move(placement));
    mLiveEntities.push_back(entity);
    markSceneDirty();
    markLightsDirty();
    return entity;
}

void SceneViewportLayer::deleteEntity(Entity entity) {
    if (hasRenderable(entity)) return;

    for (std::size_t i = 0; i < mLiveEntities.size(); ++i) {
        if (mLiveEntities[i] != entity) continue;
        mRegistry.destroy(entity);
        mWorldData.entities.erase(mWorldData.entities.begin() + static_cast<std::ptrdiff_t>(i));
        mLiveEntities.erase(mLiveEntities.begin() + static_cast<std::ptrdiff_t>(i));
        if (mSelectedEntity == entity) clearSelection();
        markSceneDirty();
        return;
    }
}

} // namespace Aello::Edit
