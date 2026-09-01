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

#include "AelloEdit/ProjectLayout.hpp"

#include <Aello/Camera/OrbitCameraController.hpp>
#include <Aello/Core/Id.hpp>
#include <Aello/Core/Logger.hpp>
#include <Aello/ECS/Transform.hpp>
#include <Aello/Platform/Vulkan/VulkanPerspectiveCamera.hpp>
#include <Aello/Renderer/IPipeline.hpp>
#include <Aello/Renderer/IRenderTarget.hpp>
#include <Aello/Renderer/IRenderer.hpp>
#include <Aello/Renderer/IShader.hpp>
#include <Aello/Renderer/Light.hpp>
#include <Aello/Renderer/LightComponents.hpp>
#include <Aello/Renderer/MeshComponent.hpp>
#include <Aello/Renderer/RenderableRef.hpp>
#include <Aello/Renderer/Renderables/MeshRenderable.hpp>
#include <Aello/Renderer/Renderables/SpriteRenderable.hpp>
#include <Aello/Renderer/SpriteComponent.hpp>
#include <Aello/Resource/AssetId.hpp>
#include <Aello/Resource/IMaterialAsset.hpp>
#include <Aello/Resource/IMeshAsset.hpp>
#include <Aello/Resource/ResourceManager.hpp>
#include <Aello/Serialization/ComponentRegistry.hpp>
#include <Aello/World/IEntityAsset.hpp>

#include <glm/glm.hpp>

#include <exception>

namespace Aello::Edit {

SceneViewportLayer::SceneViewportLayer(uint32_t widthPx, uint32_t heightPx, ResourceManager& resourceManager)
    : mResourceManager(resourceManager), mWidthPx(widthPx), mHeightPx(heightPx) {}

void SceneViewportLayer::onAttach(IRenderer& renderer) {
    mRenderTarget = renderer.createColorRenderTarget(mWidthPx, mHeightPx, glm::vec4(0.05f, 0.05f, 0.07f, 1.0f));

    float aspect = static_cast<float>(mWidthPx) / static_cast<float>(mHeightPx);
    auto camera = std::make_shared<VulkanPerspectiveCamera>(50.0f, aspect, 0.05f, 200.0f);

    auto controller = std::make_unique<OrbitCameraController>(camera, glm::vec3(0.0f), 8.0f, 0.0f, glm::radians(20.0f));
    mOrbitController = controller.get();
    setCameraController(std::move(controller));

    auto gridVertexShader = renderer.loadShader(IShader::Stage::Vertex, AssetId{"shader.grid_vert"});
    auto gridFragmentShader = renderer.loadShader(IShader::Stage::Fragment, AssetId{"shader.grid_frag"});
    PipelineDesc gridPipelineDesc = PipelineDesc{}
                                        .withShader(gridVertexShader)
                                        .withShader(gridFragmentShader)
                                        .withBlendMode(BlendMode::Alpha)
                                        .withCullMode(CullMode::None)
                                        .withDepthWrite(false);
    mGridPipeline = renderer.createOffscreenPipeline(gridPipelineDesc, *mRenderTarget);

    constexpr float ceGridSizeUnits = 50.0f;
    mGrid = std::make_unique<RGrid>(mGridPipeline->getDescriptor(), ceGridSizeUnits);
    mGrid->onInit(renderer);

    auto gizmoVertexShader = renderer.loadShader(IShader::Stage::Vertex, AssetId{"shader.gizmo_vert"});
    auto gizmoFragmentShader = renderer.loadShader(IShader::Stage::Fragment, AssetId{"shader.gizmo_frag"});
    PipelineDesc gizmoPipelineDesc = PipelineDesc{}
                                         .withShader(gizmoVertexShader)
                                         .withShader(gizmoFragmentShader)
                                         .withFrontFace(WindingOrder::CounterClockwise)
                                         .withCullMode(CullMode::Back)
                                         .withDepthTest(false)
                                         .withDepthWrite(false);
    mGizmoPipeline = renderer.createOffscreenPipeline(gizmoPipelineDesc, *mRenderTarget);

    constexpr float ceGizmoSizeUnits = 0.2f;
    mGizmo = std::make_unique<RGizmoCube>(mGizmoPipeline->getDescriptor(), ceGizmoSizeUnits);
    mGizmo->onInit(renderer);

    // Light gizmos reuse the gizmo shaders (per-vertex colour, flat unlit) but as
    // a LineList - depth-tested so they read correctly against scene geometry,
    // no depth write / alpha blend so overlapping wire strokes stay readable.
    PipelineDesc lightGizmoPipelineDesc = PipelineDesc{}
                                              .withShader(gizmoVertexShader)
                                              .withShader(gizmoFragmentShader)
                                              .withTopology(Topology::LineList)
                                              .withCullMode(CullMode::None)
                                              .withBlendMode(BlendMode::Alpha)
                                              .withDepthWrite(false);
    mLightGizmoPipeline = renderer.createOffscreenPipeline(lightGizmoPipelineDesc, *mRenderTarget);
    mLightGizmos = std::make_unique<RLightGizmos>(mLightGizmoPipeline->getDescriptor());
    mLightGizmos->onInit(renderer);
}

void SceneViewportLayer::onDetach() {}

void SceneViewportLayer::onDestroy(IRenderer& renderer) {
    if (hasWorldOpen()) destroyEntities(mRegistry, renderer);
    if (mGrid) mGrid->onDestroy(renderer);
    if (mGizmo) mGizmo->onDestroy(renderer);
    if (mLightGizmos) mLightGizmos->onDestroy(renderer);
}

void SceneViewportLayer::onRender(IRenderer& /*renderer*/) {}

void SceneViewportLayer::onShadowPass(IRenderer& renderer) {
    if (not mRenderTarget) return;
    renderer.beginOffscreenPass(*mRenderTarget);
    if (hasWorldOpen()) renderEntities(mRegistry, renderer);
    if (mGrid && mGridPipeline) {
        mGridPipeline->bind(renderer);
        pushCameraTo(*mGridPipeline, renderer);
        mGrid->onRender(*mGridPipeline);
        mGridPipeline->unbind(renderer);
    }
    if (hasWorldOpen() && mLightGizmos && mLightGizmoPipeline) {
        mLightGizmoPipeline->bind(renderer);
        pushCameraTo(*mLightGizmoPipeline, renderer);
        mLightGizmos->onRender(*mLightGizmoPipeline);
        mLightGizmoPipeline->unbind(renderer);
    }
    if (mGizmo && mGizmoPipeline) {
        mGizmoPipeline->bind(renderer);
        pushCameraTo(*mGizmoPipeline, renderer);
        mGizmo->onRender(*mGizmoPipeline);
        mGizmoPipeline->unbind(renderer);
    }
    renderer.endOffscreenPass();
}

void SceneViewportLayer::onUpdate(float deltaTime, IRenderer& renderer) {
    if (mPendingOpenPath) {
        std::filesystem::path path = std::move(*mPendingOpenPath);
        mPendingOpenPath.reset();
        applyOpenWorld(path, renderer);
    }

    if (mPendingClose || not mPendingRebuilds.empty() || not mPendingDeletes.empty()) {
        std::vector<Entity> rebuilds = std::move(mPendingRebuilds);
        std::vector<Entity> deletes = std::move(mPendingDeletes);
        mPendingRebuilds.clear();
        mPendingDeletes.clear();
        // A rebuild/teardown destroys renderable pipeline/textures/descriptor
        // sets; the previous frame's command buffer may still reference them on
        // the GPU. An editor can afford the stall to do this safely.
        renderer.waitIdle();
        if (mPendingClose) {
            mPendingClose = false;
            teardownOpenWorld(renderer);
        } else {
            for (Entity entity : rebuilds)
                applyRenderableRebuild(entity, renderer);
            for (Entity entity : deletes)
                applyEntityDelete(entity, renderer);
        }
    }

    updateCameraController(deltaTime);

    if (mGizmo && getCamera()) mGizmo->updatePlacement(*getCamera());

    if (hasWorldOpen()) {
        updateLightsFromRegistry(mRegistry);
        ensureViewportLighting();
        updateEntities(mRegistry, deltaTime);
        refreshLightGizmos(renderer);
    }
}

void SceneViewportLayer::ensureViewportLighting() {
    bool worldHasLights = false;
    mRegistry.each<PointLightComponent>([&](Entity, PointLightComponent&) {
        worldHasLights = true;
    });
    mRegistry.each<SpotLightComponent>([&](Entity, SpotLightComponent&) {
        worldHasLights = true;
    });
    mRegistry.each<DirectionalLightComponent>([&](Entity, DirectionalLightComponent&) {
        worldHasLights = true;
    });
    if (worldHasLights) return;

    if (not getLights()) setLights(std::make_shared<LightSet>());
    LightSet& lights = *getLights();
    if (not lights.lights.empty()) return;

    glm::vec3 direction = glm::normalize(glm::vec3(-0.4f, -1.0f, -0.3f));
    lights.lights.push_back(std::make_shared<DirectionalLight>(direction, glm::vec3(1.0f, 0.97f, 0.92f), 2.5f));
}

void SceneViewportLayer::refreshLightGizmos(IRenderer& renderer) {
    if (not mLightGizmos) return;

    // Cheap change signature: light count + each light's rounded position/range +
    // the current selection. Regenerating the wireframe on every frame would
    // churn a Vulkan buffer for no reason - a handful of lights barely moves.
    std::size_t signature = 1469598103934665603ull;
    auto mix = [&signature](float value) {
        signature ^= static_cast<std::size_t>(static_cast<long long>(value * 32.0f));
        signature *= 1099511628211ull;
    };
    auto mixEntity = [&](Entity entity) {
        mix(static_cast<float>(entity.index));
        if (mRegistry.has<Transform>(entity)) {
            const Transform& transform = mRegistry.get<Transform>(entity);
            mix(transform.position.x);
            mix(transform.position.y);
            mix(transform.position.z);
            mix(transform.orientation.x + transform.orientation.w);
        }
    };
    mRegistry.each<PointLightComponent>([&](Entity e, PointLightComponent& l) {
        mixEntity(e);
        mix(l.range);
    });
    mRegistry.each<SpotLightComponent>([&](Entity e, SpotLightComponent& l) {
        mixEntity(e);
        mix(l.range);
        mix(l.outerConeAngle);
    });
    mRegistry.each<DirectionalLightComponent>([&](Entity e, DirectionalLightComponent&) {
        mixEntity(e);
    });
    if (mSelectedEntity) mix(static_cast<float>(mSelectedEntity->index + 1));

    if (signature == mLightGizmoSignature) return;
    mLightGizmoSignature = signature;
    renderer.waitIdle();
    mLightGizmos->rebuild(renderer, mRegistry, mSelectedEntity);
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

void SceneViewportLayer::teardownOpenWorld(IRenderer& renderer) {
    if (not hasWorldOpen()) return;
    destroyEntities(mRegistry, renderer);
    for (Entity entity : mLiveEntities) {
        if (mRegistry.isValid(entity)) mRegistry.destroy(entity);
    }
    mLiveEntities.clear();
    mWorldData = WorldData{};
    mWorldAsset.reset();
    clearSelection();
}

void SceneViewportLayer::closeWorld() {
    mPendingClose = true;
}

void SceneViewportLayer::applyOpenWorld(const std::filesystem::path& path, IRenderer& renderer) {
    teardownOpenWorld(renderer);

    mWorldAsset = mResourceManager.load<IWorldAsset>(path);
    mWorldData = *mWorldAsset->getData();
    mLiveEntities = mWorldAsset->instantiate(mRegistry, renderer, mRenderTarget.get());
    mDirty = false;
    markLightsDirty();

    int pointLights = 0;
    int spotLights = 0;
    int directionalLights = 0;
    int lightsWithoutTransform = 0;
    mRegistry.each<PointLightComponent>([&](Entity e, PointLightComponent&) {
        ++pointLights;
        if (not mRegistry.has<Transform>(e)) ++lightsWithoutTransform;
    });
    mRegistry.each<SpotLightComponent>([&](Entity e, SpotLightComponent&) {
        ++spotLights;
        if (not mRegistry.has<Transform>(e)) ++lightsWithoutTransform;
    });
    mRegistry.each<DirectionalLightComponent>([&](Entity e, DirectionalLightComponent&) {
        ++directionalLights;
        if (not mRegistry.has<Transform>(e)) ++lightsWithoutTransform;
    });
    AELLO_LOG_INFO(
        "SceneViewportLayer",
        "Opened world '{}': {} entities, lights = {} point / {} spot / {} directional ({} without a Transform)",
        path.filename().string(), mLiveEntities.size(), pointLights, spotLights, directionalLights,
        lightsWithoutTransform);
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
        if (placement.prefabPath) {
            if (placement.nameOverride && not placement.nameOverride->empty()) return *placement.nameOverride;
            return std::filesystem::path(*placement.prefabPath).filename().string();
        }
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

void SceneViewportLayer::syncTransformToRenderable(Entity entity) {
    RenderableRef* ref = mRegistry.tryGet<RenderableRef>(entity);
    Transform* transform = mRegistry.tryGet<Transform>(entity);
    if (not ref || not ref->renderable || not transform) return;

    if (auto* mesh = dynamic_cast<RMesh*>(ref->renderable.get())) {
        // Full orientation + per-axis scale - see RMesh::setTransform()'s
        // glm::quat/glm::vec3 overload's own doc comment.
        mesh->setTransform(transform->position, transform->orientation, transform->scale);
    } else if (auto* sprite = dynamic_cast<RSprite*>(ref->renderable.get())) {
        if (not ref->pipeline) return;
        // Full orientation, not an in-plane-only extraction - see RSprite::
        // setRotation()'s glm::quat overload's own doc comment. (A previous
        // version of this extracted a single "yaw" angle via
        // atan2(orientation.y, orientation.w) - that's the formula for
        // rotation about the Y axis, not RSprite's own Z-axis in-plane
        // rotation, so an X or Y Transform edit silently did nothing
        // visible while Z happened to look right - the real bug this
        // replaces.)
        sprite->setCenter(*ref->pipeline, transform->position);
        sprite->setRotation(*ref->pipeline, transform->orientation);
        sprite->setScale(*ref->pipeline, transform->scale);
    }
}

void SceneViewportLayer::queueRenderableRebuild(Entity entity) {
    mPendingRebuilds.push_back(entity);
}

bool SceneViewportLayer::materialPathMatches(const std::string& candidate,
                                             const std::filesystem::path& changedPath) const {
    try {
        return mResourceManager.load<IMaterialAsset>(AssetId::fromString(candidate))->getPath() == changedPath;
    } catch (const std::exception&) {
        return false;
    }
}

void SceneViewportLayer::notifyAssetChanged(const std::filesystem::path& path) {
    for (std::size_t i = 0; i < mLiveEntities.size(); ++i) {
        const WorldEntityPlacement& placement = mWorldData.entities[i];
        if (placement.prefabPath) continue; // not matched yet - see this method's own doc comment
        Entity entity = mLiveEntities[i];

        if (MeshComponent* mesh = mRegistry.tryGet<MeshComponent>(entity)) {
            if (not mesh->material.empty() && materialPathMatches(mesh->material, path)) {
                queueRenderableRebuild(entity);
                continue;
            }
        }
        if (SpriteComponent* sprite = mRegistry.tryGet<SpriteComponent>(entity)) {
            if (materialPathMatches(sprite->materialPath, path)) queueRenderableRebuild(entity);
        }
    }
}

void SceneViewportLayer::applyRenderableRebuild(Entity entity, IRenderer& renderer) {
    if (not mRegistry.isValid(entity)) return;

    if (SpriteComponent* sprite = mRegistry.tryGet<SpriteComponent>(entity)) {
        applySpriteRebuild(entity, renderer, *sprite);
        return;
    }
    if (MeshComponent* mesh = mRegistry.tryGet<MeshComponent>(entity)) {
        applyMeshRebuild(entity, renderer, *mesh);
        return;
    }

    // Neither renderable component is present any more (the Inspector removed
    // it) but a stale RenderableRef is still being drawn - tear it down.
    if (RenderableRef* stale = mRegistry.tryGet<RenderableRef>(entity)) {
        if (stale->renderable) stale->renderable->onDestroy(renderer);
        mRegistry.remove<RenderableRef>(entity);
    }
}

void SceneViewportLayer::applySpriteRebuild(Entity entity, IRenderer& renderer, SpriteComponent& sprite) {
    try {
        auto materialAsset = mResourceManager.load<IMaterialAsset>(AssetId::fromString(sprite.materialPath));
        MaterialInstance material = materialAsset->instantiate(renderer, mRenderTarget.get());
        std::shared_ptr<IPipeline> pipeline = material.pipeline; // copy out before moving material below

        Transform* transform = mRegistry.tryGet<Transform>(entity);
        glm::vec3 center = transform ? transform->position : glm::vec3(0.0f);
        auto renderable = RSprite::fromMaterial(std::move(material), center, sprite.size, sprite.color, sprite.flipX);
        if (transform) {
            renderable->setRotation(*pipeline, transform->orientation);
            renderable->setScale(*pipeline, transform->scale);
        }
        renderable->onInit(renderer);

        if (RenderableRef* old = mRegistry.tryGet<RenderableRef>(entity)) {
            if (old->renderable) old->renderable->onDestroy(renderer);
        }
        mRegistry.emplace<RenderableRef>(entity, renderable, pipeline);
    } catch (const std::exception& e) {
        AELLO_LOG_WARNING("SceneViewportLayer",
                          "Sprite material '{}' could not be loaded, leaving the previous "
                          "renderable in place: {}",
                          sprite.materialPath, e.what());
    }
}

void SceneViewportLayer::applyMeshRebuild(Entity entity, IRenderer& renderer, MeshComponent& mesh) {
    if (mesh.mesh.empty() || mesh.material.empty()) return;

    try {
        auto meshAsset = mResourceManager.load<IMeshAsset>(AssetId::fromString(mesh.mesh));
        auto materialAsset = mResourceManager.load<IMaterialAsset>(AssetId::fromString(mesh.material));

        Transform* transform = mRegistry.tryGet<Transform>(entity);
        glm::vec3 center = transform ? transform->position : glm::vec3(0.0f);
        glm::vec3 scale = transform ? transform->scale : glm::vec3(1.0f);
        glm::quat orientation = transform ? transform->orientation : glm::quat(1.0f, 0.0f, 0.0f, 0.0f);

        auto renderable = std::make_shared<RMesh>(materialAsset, meshAsset, center, scale.x, 0.0f, mRenderTarget.get());
        renderable->setTransform(center, orientation, scale); // full 3D rotation + per-axis scale
        renderable->onInit(renderer);

        if (RenderableRef* old = mRegistry.tryGet<RenderableRef>(entity)) {
            if (old->renderable) old->renderable->onDestroy(renderer);
        }
        mRegistry.emplace<RenderableRef>(entity, renderable, renderable->getMaterial().pipeline);
    } catch (const std::exception& e) {
        AELLO_LOG_WARNING("SceneViewportLayer",
                          "Mesh material '{}' could not be loaded, leaving the previous renderable in place: {}",
                          mesh.material, e.what());
    }
}

Entity SceneViewportLayer::createEntity(const std::string& name) {
    Entity entity = mRegistry.create();
    mRegistry.emplace<Transform>(entity, Transform{});

    WorldEntityPlacement placement;
    placement.id = generateId();
    placement.inlineEntity.name = name;
    placement.inlineEntity.transform = Transform{};
    mWorldData.entities.push_back(std::move(placement));
    mLiveEntities.push_back(entity);
    markSceneDirty();
    return entity;
}

Entity SceneViewportLayer::placePrefab(const std::string& prefabRef, IRenderer& renderer) {
    auto prefab = mResourceManager.load<IEntityAsset>(AssetId::fromString(prefabRef));
    Entity entity = prefab->instantiate(mRegistry, renderer, mRenderTarget.get());

    WorldEntityPlacement placement;
    placement.id = generateId();
    placement.prefabPath = prefabRef;
    mWorldData.entities.push_back(std::move(placement));
    mLiveEntities.push_back(entity);
    markSceneDirty();
    markLightsDirty();
    return entity;
}

void SceneViewportLayer::deleteEntity(Entity entity) {
    mPendingDeletes.push_back(entity);
}

void SceneViewportLayer::applyEntityDelete(Entity entity, IRenderer& renderer) {
    for (std::size_t i = 0; i < mLiveEntities.size(); ++i) {
        if (mLiveEntities[i] != entity) continue;

        if (RenderableRef* ref = mRegistry.tryGet<RenderableRef>(entity)) {
            if (ref->renderable) ref->renderable->onDestroy(renderer);
        }
        mRegistry.destroy(entity);
        mWorldData.entities.erase(mWorldData.entities.begin() + static_cast<std::ptrdiff_t>(i));
        mLiveEntities.erase(mLiveEntities.begin() + static_cast<std::ptrdiff_t>(i));
        if (mSelectedEntity == entity) clearSelection();
        markSceneDirty();
        markLightsDirty();
        return;
    }
}

bool SceneViewportLayer::convertToPrefab(Entity entity, const std::string& prefabName) {
    WorldEntityPlacement* placement = getPlacement(entity);
    if (not placement || placement->prefabPath) return false;

    std::string stem = prefabName;
    if (stem.ends_with(".entity.xml")) stem.resize(stem.size() - std::string(".entity.xml").size());
    if (stem.empty()) return false;

    const std::filesystem::path& projectDir = mResourceManager.getBaseDirectory();
    if (projectDir.empty()) return false;
    std::filesystem::path path = projectDir / "entities" / (stem + ".entity.xml");

    // Build the prefab body from the live entity, not just placement.inlineEntity:
    // pick up its current Transform and re-sync every registered component so
    // nothing edited-but-not-yet-synced is lost.
    EntityData data = placement->inlineEntity;
    data.name = stem;
    if (Transform* transform = mRegistry.tryGet<Transform>(entity)) data.transform = *transform;
    for (const ComponentRegistryEntry& entry : ComponentRegistry::instance().all())
        entry.syncLiveToData(mRegistry, entity, data);

    try {
        IEntityAsset::writeNewFile(path, data);
        mResourceManager.load<IEntityAsset>(path);
        mResourceManager.registerAsset(ProjectLayout::friendlyAssetId(path, projectDir), path);
    } catch (const std::exception& e) {
        AELLO_LOG_WARNING("SceneViewportLayer", "Failed to convert entity to prefab {}: {}", path.string(), e.what());
        return false;
    }

    placement->prefabPath = ProjectLayout::friendlyAssetId(path, projectDir);
    placement->nameOverride = stem;
    placement->transformOverride = data.transform;
    placement->inlineEntity = EntityData{};
    markSceneDirty();
    return true;
}

} // namespace Aello::Edit
