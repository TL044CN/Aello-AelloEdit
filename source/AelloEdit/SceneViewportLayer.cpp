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

#include "AelloEdit/MaterialScaffold.hpp"
#include "AelloEdit/ProjectLayout.hpp"

#include <Aello/Camera/CameraBuilder.hpp>
#include <Aello/Camera/ICamera.hpp>
#include <Aello/Camera/OrbitCameraController.hpp>
#include <Aello/Core/Id.hpp>
#include <Aello/Core/Input.hpp>
#include <Aello/Core/Logger.hpp>
#include <Aello/ECS/Transform.hpp>
#include <Aello/Renderer/BoundingSphere.hpp>
#include <Aello/Renderer/CameraComponents.hpp>
#include <Aello/Renderer/IPipeline.hpp>
#include <Aello/Renderer/IRenderTarget.hpp>
#include <Aello/Renderer/IRenderer.hpp>
#include <Aello/Renderer/IShader.hpp>
#include <Aello/Renderer/ITexture.hpp>
#include <Aello/Renderer/Light.hpp>
#include <Aello/Renderer/LightComponents.hpp>
#include <Aello/Renderer/MeshComponent.hpp>
#include <Aello/Renderer/RenderableRef.hpp>
#include <Aello/Renderer/Scene/DrawListBuilder.hpp>
#include <Aello/Renderer/Scene/PostProcessing.hpp>
#include <Aello/Renderer/Renderables/MeshRenderable.hpp>
#include <Aello/Renderer/ParticleRuntime.hpp>
#include <Aello/Renderer/Renderables/SpriteRenderable.hpp>
#include <Aello/Renderer/SpriteComponent.hpp>
#include <Aello/Resource/AssetId.hpp>
#include <Aello/Resource/IMaterialAsset.hpp>
#include <Aello/Resource/IParticleEmitterAsset.hpp>
#include <Aello/Resource/IMeshAsset.hpp>
#include <Aello/Resource/ResourceManager.hpp>
#include <Aello/Serialization/ComponentRegistry.hpp>
#include <Aello/World/IEntityAsset.hpp>

#include <Aello_Physics/Components/Colliders.hpp>
#include <Aello_Physics/Components/RigidBody.hpp>

#ifdef AELLO_EDIT_HAS_SCRIPTING
#include <Aello_Script/Native/BehaviorRegistry.hpp>
#include <Aello_Script/SceneCommands.hpp>
#ifdef AELLO_SCRIPT_HAS_MANAGED
#include <Aello_Script/IScriptAsset.hpp>
#endif
#endif

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cmath>
#include <exception>
#include <limits>

namespace Aello::Edit {

namespace {
/// @brief The editor viewport's own orbit camera - its projection is fixed, so
///        these also feed getGizmoGlProjection()'s ImGuizmo matrix
constexpr float ceViewportCameraFovYDegrees = 50.0f;
constexpr float ceViewportCameraNear = 0.05f;
constexpr float ceViewportCameraFar = 200.0f;
} // namespace

SceneViewportLayer::SceneViewportLayer(uint32_t widthPx, uint32_t heightPx, ResourceManager& resourceManager)
    : mResourceManager(resourceManager), mWidthPx(widthPx), mHeightPx(heightPx) {}

SceneViewportLayer::~SceneViewportLayer() = default;

void SceneViewportLayer::onAttach(IRenderer& renderer) {
    mRenderTarget = renderer.createColorRenderTarget(mWidthPx, mHeightPx, glm::vec4(0.05f, 0.05f, 0.07f, 1.0f));
    mHdrTarget = renderer.createColorRenderTarget(mWidthPx, mHeightPx, glm::vec4(0.05f, 0.05f, 0.07f, 1.0f),
                                                  ITexture::Format::RGBA16F);
    mViewportPost = std::make_unique<PostProcessing>(renderer, mRenderTarget.get());
    initShadows(renderer, &mRegistry);

    auto camera = CameraBuilder{}
                      .perspective()
                      .fovY(ceViewportCameraFovYDegrees)
                      .aspectRatio(getAspectRatio())
                      .nearFar(ceViewportCameraNear, ceViewportCameraFar)
                      .build();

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

    mColliderGizmos = std::make_unique<RColliderGizmos>(mLightGizmoPipeline->getDescriptor());
    mColliderGizmos->onInit(renderer);

    auto gizmoFillFragmentShader = renderer.loadShader(IShader::Stage::Fragment, AssetId{"shader.gizmo_fill_frag"});
    PipelineDesc cameraGizmoFillPipelineDesc = PipelineDesc{}
                                                   .withShader(gizmoVertexShader)
                                                   .withShader(gizmoFillFragmentShader)
                                                   .withCullMode(CullMode::None)
                                                   .withBlendMode(BlendMode::Alpha)
                                                   .withDepthWrite(false);
    mCameraGizmoFillPipeline = renderer.createOffscreenPipeline(cameraGizmoFillPipelineDesc, *mRenderTarget);
    mCameraGizmos = std::make_unique<RCameraGizmos>(mLightGizmoPipeline->getDescriptor(),
                                                    mCameraGizmoFillPipeline->getDescriptor());
    mCameraGizmos->onInit(renderer);
}

void SceneViewportLayer::onDetach() {}

void SceneViewportLayer::onDestroy(IRenderer& renderer) {
    if (hasWorldOpen()) destroyEntities(mRegistry, renderer);
    if (mGrid) mGrid->onDestroy(renderer);
    if (mGizmo) mGizmo->onDestroy(renderer);
    if (mLightGizmos) mLightGizmos->onDestroy(renderer);
    if (mColliderGizmos) mColliderGizmos->onDestroy(renderer);
    if (mCameraGizmos) mCameraGizmos->onDestroy(renderer);
    if (mViewportPost) mViewportPost->destroy(renderer);
    ILayer::onDestroy(renderer);
}

void SceneViewportLayer::onRender(IRenderer& /*renderer*/) {}

void SceneViewportLayer::registerSceneShadowReceivers() {
    mRegistry.each<RenderableRef>([this](Entity, RenderableRef& ref) {
        if (ref.pipeline && ref.pipeline->usesShadow2DMatrices()) registerShadowReceiver(ref.pipeline);
        for (const std::shared_ptr<IPipeline>& submesh : ref.submeshPipelines) {
            if (submesh && submesh->usesShadow2DMatrices()) registerShadowReceiver(submesh);
        }
    });
}

void SceneViewportLayer::onOffscreenPass(IRenderer& renderer) {
    if (not mRenderTarget || not mHdrTarget) return;

    renderer.beginOffscreenPass(*mHdrTarget);
    if (hasWorldOpen())
        renderEntities(mRegistry, renderer, [this](Entity entity) {
            return isEntityViewportVisible(entity);
        });
    renderer.endOffscreenPass();

    renderer.beginOffscreenPass(*mRenderTarget);
    mViewportPost->tonemap(renderer, *mHdrTarget);
    if (showEditorAids()) {
        std::vector<Aello::LooseRenderable> aids;
        if (mGrid) aids.push_back({mGrid.get()});
        if (mGizmo) aids.push_back({mGizmo.get()});
        if (hasWorldOpen()) {
            if (mLightGizmos) aids.push_back({mLightGizmos.get()});
            if (mColliderGizmos) aids.push_back({mColliderGizmos.get()});
            if (mCameraGizmos) aids.push_back({mCameraGizmos.get()});
        }
        mSceneRenderer.render(aids, renderer, getCamera(), nullptr);
    }
    renderer.endOffscreenPass();
}

void SceneViewportLayer::onUpdate(float deltaTime, IRenderer& renderer) {
    if (mPendingOpenPath) {
        std::filesystem::path path = std::move(*mPendingOpenPath);
        mPendingOpenPath.reset();
        applyOpenWorld(path, renderer);
    }

    if (mPendingClose || mPendingStop || not mPendingRebuilds.empty() || not mPendingDeletes.empty()) {
        std::vector<Entity> rebuilds = std::move(mPendingRebuilds);
        std::vector<Entity> deletes = std::move(mPendingDeletes);
        mPendingRebuilds.clear();
        mPendingDeletes.clear();
        renderer.waitIdle();
        if (mPendingClose) {
            mPendingClose = false;
            mPendingStop = false;
            teardownOpenWorld(renderer);
        } else if (mPendingStop) {
            mPendingStop = false;
            resetWorldToAuthored(renderer);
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
        if (mPlayState == PlayState::Playing) {
            const float step = std::min(deltaTime, 0.05f);
            if (mCameraControllerSystem) mCameraControllerSystem->update(step);
            if (mAudioComponentSystem) mAudioComponentSystem->update(step);
            updateCameraFromRegistry(mRegistry, getAspectRatio());
#ifdef AELLO_EDIT_HAS_SCRIPTING
            if (mScriptSystem) mScriptSystem->update(step);
#endif
            if (mPhysics) {
                mPhysics->step(step);
#ifdef AELLO_EDIT_HAS_SCRIPTING
                if (mScriptSystem) mScriptSystem->dispatchCollisions(mPhysics->getContacts()); // after resolve
#endif
                for (Entity entity : mLiveEntities)
                    syncTransformToRenderable(entity);
                markLightsDirty();
            }
#ifdef AELLO_EDIT_HAS_SCRIPTING
            for (Entity dead : Script::SceneCommands::instance().takeDestroyRequests())
                despawnLiveEntity(dead, renderer);
            for (const auto& request : Script::SceneCommands::instance().takeTintRequests())
                applyRenderTint(request.entity, request.color);
            for (const auto& request : Script::SceneCommands::instance().takeMaterialFrameRequests())
                applyRenderMaterialFrame(request.entity, request.index);
#endif
        }
        updateLightsFromRegistry(mRegistry);
        ensureViewportLighting();
        registerSceneShadowReceivers();
        updateEntities(mRegistry, deltaTime);
        if (showEditorAids()) {
            refreshLightGizmos(renderer);
            refreshColliderGizmos(renderer);
            refreshCameraGizmos(renderer);
        }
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

    std::size_t signature = 1469598103934665603ull;
    auto mix = [&signature](float value) {
        signature ^= static_cast<std::size_t>(static_cast<long long>(value * 32.0f));
        signature *= 1099511628211ull;
    };
    auto mixEntity = [&](Entity entity) {
        mix(static_cast<float>(entity.index));
        mix(isEntityViewportVisible(entity) ? 1.0f : 0.0f);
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
    mRegistry.each<Transform>([&](Entity e, Transform&) {
        mixEntity(e);
    });
    if (mSelectedEntity) mix(static_cast<float>(mSelectedEntity->index + 1));
    mix(mPlayState == PlayState::Playing ? 1.0f : 0.0f);

    if (signature == mLightGizmoSignature) return;
    mLightGizmoSignature = signature;
    renderer.waitIdle();
    mLightGizmos->rebuild(renderer, mRegistry, mSelectedEntity, [this](Entity e) {
        return isEntityViewportVisible(e);
    });
}

void SceneViewportLayer::refreshColliderGizmos(IRenderer& renderer) {
    if (not mColliderGizmos) return;

    std::size_t signature = 1469598103934665603ull;
    auto mix = [&signature](float value) {
        signature ^= static_cast<std::size_t>(static_cast<long long>(value * 256.0f));
        signature *= 1099511628211ull;
    };
    auto mixVec3 = [&](const glm::vec3& v) {
        mix(v.x);
        mix(v.y);
        mix(v.z);
    };

    if (mSelectedEntity && mRegistry.isValid(*mSelectedEntity)) {
        Entity entity = *mSelectedEntity;
        mix(static_cast<float>(entity.index + 1));
        mix(isEntityViewportVisible(entity) ? 1.0f : 0.0f);
        if (const Transform* transform = mRegistry.tryGet<Transform>(entity)) {
            mixVec3(transform->position);
            mix(transform->orientation.x + transform->orientation.y + transform->orientation.z +
                transform->orientation.w);
        }
        if (const auto* box = mRegistry.tryGet<Physics::AABBCollider>(entity)) {
            mixVec3(box->halfExtents);
            mixVec3(box->offset);
        }
        if (const auto* obb = mRegistry.tryGet<Physics::OBBCollider>(entity)) {
            mixVec3(obb->halfExtents);
            mixVec3(obb->offset);
        }
        if (const auto* sphere = mRegistry.tryGet<Physics::SphereCollider>(entity)) {
            mix(sphere->radius);
            mixVec3(sphere->offset);
        }
        if (const auto* plane = mRegistry.tryGet<Physics::PlaneCollider>(entity)) {
            mixVec3(plane->normal);
            mix(plane->distance);
        }
    }

    mix(mPlayState == PlayState::Playing ? 1.0f : 0.0f);

    if (signature == mColliderGizmoSignature) return;
    mColliderGizmoSignature = signature;
    renderer.waitIdle();
    mColliderGizmos->rebuild(renderer, mRegistry, mSelectedEntity, [this](Entity e) {
        return isEntityViewportVisible(e);
    });
}

void SceneViewportLayer::refreshCameraGizmos(IRenderer& renderer) {
    if (not mCameraGizmos) return;

    std::size_t signature = 1469598103934665603ull;
    auto mix = [&signature](float value) {
        signature ^= static_cast<std::size_t>(static_cast<long long>(value * 64.0f));
        signature *= 1099511628211ull;
    };
    auto mixCamera = [&](Entity entity, float a, float nearPlane, float farPlane) {
        mix(static_cast<float>(entity.index + 1));
        mix(isEntityViewportVisible(entity) ? 1.0f : 0.0f);
        if (const Transform* transform = mRegistry.tryGet<Transform>(entity)) {
            mix(transform->position.x);
            mix(transform->position.y);
            mix(transform->position.z);
            mix(transform->orientation.x + transform->orientation.y + transform->orientation.z +
                transform->orientation.w);
        }
        mix(a);
        mix(nearPlane);
        mix(farPlane);
    };
    mRegistry.each<PerspectiveCameraComponent>([&](Entity e, PerspectiveCameraComponent& c) {
        mixCamera(e, c.fovYDegrees, c.nearPlane, c.farPlane);
    });
    mRegistry.each<OrthographicCameraComponent>([&](Entity e, OrthographicCameraComponent& c) {
        mixCamera(e, c.orthographicSize, c.nearPlane, c.farPlane);
    });
    if (mSelectedEntity) mix(static_cast<float>(mSelectedEntity->index + 1) * 7.0f);
    mix(getAspectRatio() * 1000.0f);
    mix(mPlayState == PlayState::Playing ? 1.0f : 0.0f);

    if (signature == mCameraGizmoSignature) return;
    mCameraGizmoSignature = signature;
    renderer.waitIdle();
    mCameraGizmos->rebuild(renderer, mRegistry, mSelectedEntity, getAspectRatio(), [this](Entity e) {
        return isEntityViewportVisible(e);
    });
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
    mPlayState = PlayState::Stopped;
    mPendingStop = false;
#ifdef AELLO_EDIT_HAS_SCRIPTING
    Script::SceneCommands::instance().clear();
    if (mScriptSystem) {
        mScriptSystem->shutdown();
        mScriptSystem.reset();
    }
#endif
    mPhysics.reset();
    if (mCameraControllerSystem) {
        mCameraControllerSystem->shutdown();
        mCameraControllerSystem.reset();
    }
    if (mAudioComponentSystem) {
        mAudioComponentSystem->shutdown();
        mAudioComponentSystem.reset();
    }
    clearRegistryCamera();
    setCamera(mOrbitController->getCamera());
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

void SceneViewportLayer::play() {
    if (mPlayState == PlayState::Playing || not hasWorldOpen()) return;

    if (mPlayState == PlayState::Paused) {
        if (mAudioComponentSystem) mAudioComponentSystem->setPaused(false);
        mPlayState = PlayState::Playing;
        return;
    }

    if (not mPhysics) mPhysics.emplace(mRegistry, mWorldData.metadata.gravity);
    mPhysics->setGravity(mWorldData.metadata.gravity);
#ifdef AELLO_EDIT_HAS_SCRIPTING
    Script::SceneCommands::instance().clear();
    if (not mScriptSystem) mScriptSystem.emplace(mRegistry, mScriptBackend, Aello::Input::instance());
    mScriptSystem->onWorldLoaded(); // instantiate + onCreate before the first update/step
#endif
    if (not mCameraControllerSystem) mCameraControllerSystem.emplace(mRegistry, Aello::Input::instance());
    if (not mAudioComponentSystem) mAudioComponentSystem.emplace(mRegistry);
    mAudioComponentSystem->onWorldLoaded(); // playOnStart clips fire before the first update/step
    mPlayState = PlayState::Playing;
}

void SceneViewportLayer::pause() {
    if (mPlayState != PlayState::Playing) return;
    if (mAudioComponentSystem) mAudioComponentSystem->setPaused(true);
    mPlayState = PlayState::Paused;
}

void SceneViewportLayer::stop() {
    if (mPlayState == PlayState::Stopped) return;
    mPendingStop = true;
}

void SceneViewportLayer::despawnLiveEntity(Entity entity, IRenderer& renderer) {
    auto it = std::find(mLiveEntities.begin(), mLiveEntities.end(), entity);
    if (it == mLiveEntities.end()) return;

    if (RenderableRef* ref = mRegistry.tryGet<RenderableRef>(entity)) {
        if (ref->renderable) ref->renderable->onDestroy(renderer);
    }
    if (mRegistry.isValid(entity)) mRegistry.destroy(entity);
    mLiveEntities.erase(it);
    if (mSelectedEntity == entity) clearSelection();
    markLightsDirty();
}

void SceneViewportLayer::applyRenderTint(Entity entity, const glm::vec3& color) {
    RenderableRef* ref = mRegistry.tryGet<RenderableRef>(entity);
    if (not ref || not ref->renderable) return;
    if (auto* sprite = dynamic_cast<RSprite*>(ref->renderable.get())) {
        if (ref->pipeline) sprite->setColor(*ref->pipeline, color);
    } else if (auto* mesh = dynamic_cast<RMesh*>(ref->renderable.get())) {
        mesh->setTint(color);
    }
}

void SceneViewportLayer::applyRenderMaterialFrame(Entity entity, int index) {
    RenderableRef* ref = mRegistry.tryGet<RenderableRef>(entity);
    if (not ref || not ref->renderable) return;
    if (auto* sprite = dynamic_cast<RSprite*>(ref->renderable.get())) {
        if (ref->pipeline) sprite->setMaterialFrame(*ref->pipeline, index);
    } else if (auto* mesh = dynamic_cast<RMesh*>(ref->renderable.get())) {
        mesh->setMaterialFrame(index);
    }
}

void SceneViewportLayer::resetWorldToAuthored(IRenderer& renderer) {
    if (not hasWorldOpen()) {
        mPlayState = PlayState::Stopped;
        return;
    }

#ifdef AELLO_EDIT_HAS_SCRIPTING
    if (mScriptSystem) {
        mScriptSystem->shutdown(); // OnDestroy runs while the entities still exist
        mScriptSystem.reset();
    }
    Script::SceneCommands::instance().clear();
#endif
    mPhysics.reset();
    if (mCameraControllerSystem) {
        mCameraControllerSystem->shutdown();
        mCameraControllerSystem.reset();
    }
    if (mAudioComponentSystem) {
        mAudioComponentSystem->shutdown();
        mAudioComponentSystem.reset();
    }

    destroyEntities(mRegistry, renderer);
    for (Entity entity : mLiveEntities) {
        if (mRegistry.isValid(entity)) mRegistry.destroy(entity);
    }
    mLiveEntities.clear();
    clearSelection();

    mLiveEntities = mWorldAsset->instantiate(mWorldData, mRegistry, renderer, mHdrTarget.get());

    mPlayState = PlayState::Stopped;
    markLightsDirty();

    clearRegistryCamera();
    setCamera(mOrbitController->getCamera());
}

#ifdef AELLO_EDIT_HAS_SCRIPTING
void SceneViewportLayer::setScriptAsset(std::shared_ptr<Script::IScriptAsset> asset) {
#ifdef AELLO_SCRIPT_HAS_MANAGED
    mManagedScriptBackend.setScriptAsset(std::move(asset));
#else
    (void)asset;
#endif
}

std::vector<std::string> SceneViewportLayer::scriptBehaviorNames() const {
    std::vector<std::string> names = Script::BehaviorRegistry::instance().names();
#ifdef AELLO_SCRIPT_HAS_MANAGED
    std::vector<std::string> managed = mManagedScriptBackend.behaviorNames();
    names.insert(names.end(), managed.begin(), managed.end());
#endif
    return names;
}

std::vector<Script::PropertyDescriptor>
SceneViewportLayer::scriptPropertyDescriptors(const std::string& behaviorName) const {
#ifdef AELLO_SCRIPT_HAS_MANAGED
    return mManagedScriptBackend.describeProperties(behaviorName);
#else
    (void)behaviorName;
    return {};
#endif
}
#endif

void SceneViewportLayer::applyOpenWorld(const std::filesystem::path& path, IRenderer& renderer) {
    teardownOpenWorld(renderer);

    mWorldAsset = mResourceManager.load<IWorldAsset>(path);
    mWorldData = *mWorldAsset->getData();
    mLiveEntities = mWorldAsset->instantiate(mRegistry, renderer, mHdrTarget.get());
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
            std::string ref = *placement.prefabPath;
            if (AssetId::hasReferencePrefix(ref)) ref.erase(0, 1);
            return std::filesystem::path(ref).filename().string();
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

bool SceneViewportLayer::isEntityViewportVisible(Entity entity) {
    const WorldEntityPlacement* placement = getPlacement(entity);
    if (not placement) return true;
    return mPlayState == PlayState::Playing ? not placement->playHidden : not placement->editorHidden;
}

void SceneViewportLayer::syncTransformToRenderable(Entity entity) {
    RenderableRef* ref = mRegistry.tryGet<RenderableRef>(entity);
    Transform* transform = mRegistry.tryGet<Transform>(entity);
    if (not ref || not ref->renderable || not transform) return;

    if (auto* mesh = dynamic_cast<RMesh*>(ref->renderable.get())) {
        mesh->setTransform(transform->position, transform->orientation, transform->scale);
    } else if (auto* sprite = dynamic_cast<RSprite*>(ref->renderable.get())) {
        if (not ref->pipeline) return;
        sprite->setCenter(*ref->pipeline, transform->position);
        sprite->setRotation(*ref->pipeline, transform->orientation);
        sprite->setScale(*ref->pipeline, transform->scale);
    }
}

void SceneViewportLayer::queueRenderableRebuild(Entity entity) {
    if (std::find(mPendingRebuilds.begin(), mPendingRebuilds.end(), entity) != mPendingRebuilds.end()) return;
    mPendingRebuilds.push_back(entity);
}

void SceneViewportLayer::rebuildEmittersUsing(const std::filesystem::path& path) {
    for (Entity entity : mLiveEntities) {
        const ParticleComponent* particles = mRegistry.tryGet<ParticleComponent>(entity);
        if (not particles || particles->emitter.empty()) continue;
        try {
            auto asset = mResourceManager.load<IParticleEmitterAsset>(AssetId::fromString(particles->emitter));
            if (asset->getPath() == path) queueRenderableRebuild(entity);
        } catch (const std::exception&) {
        }
    }
}

Entity SceneViewportLayer::addParticleEntity(const std::string& emitterRef, const std::string& name) {
    Entity entity = createEntity(name);
    WorldEntityPlacement* placement = getPlacement(entity);

    ParticleComponent particles;
    particles.emitter = emitterRef;
    mRegistry.emplace<ParticleComponent>(entity, particles);
    if (placement) placement->inlineEntity.set<ParticleComponent>(std::move(particles));

    queueRenderableRebuild(entity);
    markSceneDirty();
    return entity;
}

void SceneViewportLayer::applyTransformEdit(Entity entity) {
    if (WorldEntityPlacement* placement = getPlacement(entity)) {
        if (Transform* transform = mRegistry.tryGet<Transform>(entity)) {
            if (placement->prefabPath)
                placement->transformOverride = *transform;
            else
                placement->inlineEntity.transform = *transform;
        }
        markSceneDirty();
    }
    syncTransformToRenderable(entity);
    markLightsDirty();
}

void SceneViewportLayer::persistComponents(Entity entity) {
    WorldEntityPlacement* placement = getPlacement(entity);
    if (not placement || placement->prefabPath) return;
    for (const ComponentRegistryEntry& entry : ComponentRegistry::instance().all())
        entry.syncLiveToData(mRegistry, entity, placement->inlineEntity);
    markSceneDirty();
}

void SceneViewportLayer::applyColliderEdit(Entity entity) {
    persistComponents(entity);
}

void SceneViewportLayer::fitColliderToMesh(Entity entity) {
    MeshComponent* mesh = mRegistry.tryGet<MeshComponent>(entity);
    if (not mesh || mesh->mesh.empty()) return;

    auto* box = mRegistry.tryGet<Physics::AABBCollider>(entity);
    auto* obb = mRegistry.tryGet<Physics::OBBCollider>(entity);
    auto* sphere = mRegistry.tryGet<Physics::SphereCollider>(entity);
    if (not box && not obb && not sphere) return;

    std::shared_ptr<const std::vector<MeshVertex>> vertices;
    try {
        vertices = mResourceManager.load<IMeshAsset>(AssetId::fromString(mesh->mesh))->getVertices();
    } catch (const std::exception& e) {
        AELLO_LOG_WARNING("SceneViewportLayer", "fitColliderToMesh: could not load mesh '{}': {}", mesh->mesh,
                          e.what());
        return;
    }
    if (not vertices || vertices->empty()) return;

    glm::vec3 lo(std::numeric_limits<float>::max());
    glm::vec3 hi(std::numeric_limits<float>::lowest());
    for (const MeshVertex& vertex : *vertices) {
        lo = glm::min(lo, vertex.position);
        hi = glm::max(hi, vertex.position);
    }

    glm::vec3 scale(1.0f);
    if (const Transform* transform = mRegistry.tryGet<Transform>(entity)) scale = transform->scale;
    glm::vec3 halfExtents = 0.5f * (hi - lo) * scale;
    glm::vec3 offset = 0.5f * (hi + lo) * scale;

    if (box) {
        box->halfExtents = halfExtents;
        box->offset = offset;
    }
    if (obb) {
        obb->halfExtents = halfExtents;
        obb->offset = offset;
    }
    if (sphere) {
        sphere->radius = glm::length(halfExtents); // circumscribing sphere - fully wraps the mesh
        sphere->offset = offset;
    }
    persistComponents(entity);
}

std::optional<glm::mat4> SceneViewportLayer::getGizmoGlProjection(float imageAspect) const {
    return glm::perspective(glm::radians(ceViewportCameraFovYDegrees), imageAspect, ceViewportCameraNear,
                            ceViewportCameraFar);
}

std::optional<SceneViewportLayer::PickHit> SceneViewportLayer::pickEntityAtNdc(float ndcX, float ndcY) {
    const ICamera* camera = getCamera();
    if (not camera) return std::nullopt;

    glm::mat4 invViewProj = glm::inverse(camera->getProjectionMatrix() * camera->getViewMatrix());
    glm::vec4 nearH = invViewProj * glm::vec4(ndcX, ndcY, 0.0f, 1.0f);
    glm::vec4 farH = invViewProj * glm::vec4(ndcX, ndcY, 1.0f, 1.0f);
    glm::vec3 origin = glm::vec3(nearH) / nearH.w;
    glm::vec3 dir = glm::normalize(glm::vec3(farH) / farH.w - origin);

    constexpr float ceMarkerRadius = 0.3f;

    std::optional<PickHit> best;
    float bestT = 0.0f;
    for (Entity entity : mLiveEntities) {
        glm::vec3 center;
        float radius = ceMarkerRadius;
        if (const RenderableRef* ref = mRegistry.tryGet<RenderableRef>(entity);
            ref && ref->renderable && not mRegistry.tryGet<ParticleComponent>(entity) &&
            ref->renderable->getBoundingSphere()) {
            BoundingSphere sphere = *ref->renderable->getBoundingSphere();
            center = sphere.center;
            radius = sphere.radius;
        } else if (const Transform* transform = mRegistry.tryGet<Transform>(entity)) {
            center = transform->position;
        } else {
            continue;
        }

        glm::vec3 toCenter = origin - center;
        float b = glm::dot(toCenter, dir);
        float c = glm::dot(toCenter, toCenter) - radius * radius;
        float discriminant = b * b - c;
        if (discriminant < 0.0f) continue;
        float t = -b - std::sqrt(discriminant);
        if (t < 0.0f) t = -b + std::sqrt(discriminant);
        if (t < 0.0f) continue;

        if (not best || t < bestT) {
            best = PickHit{entity, center, radius};
            bestT = t;
        }
    }
    return best;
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
    rebuildEmittersUsing(path);

    for (std::size_t i = 0; i < mLiveEntities.size(); ++i) {
        const WorldEntityPlacement& placement = mWorldData.entities[i];
        if (placement.prefabPath) continue; // not matched yet - see this method's own doc comment
        Entity entity = mLiveEntities[i];

        if (MeshComponent* mesh = mRegistry.tryGet<MeshComponent>(entity)) {
            if (not mesh->material.empty() && materialPathMatches(mesh->material, path)) {
                queueRenderableRebuild(entity);
                continue;
            }
            try {
                auto meshAsset = mResourceManager.load<IMeshAsset>(AssetId::fromString(mesh->mesh));
                bool hit = meshAsset->getPath() == path;
                for (const SubmeshSpec& spec : meshAsset->getSubmeshSpecs()) {
                    if (materialPathMatches(spec.materialRef, path)) hit = true;
                }
                if (hit) {
                    queueRenderableRebuild(entity);
                    continue;
                }
            } catch (const std::exception&) {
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

    if (ParticleComponent* particles = mRegistry.tryGet<ParticleComponent>(entity);
        particles && not particles->emitter.empty()) {
        applyParticleRebuild(entity, renderer, *particles);
        return;
    }

    if (RenderableRef* stale = mRegistry.tryGet<RenderableRef>(entity)) {
        if (stale->renderable) stale->renderable->onDestroy(renderer);
        mRegistry.remove<RenderableRef>(entity);
    }
}

void SceneViewportLayer::applyParticleRebuild(Entity entity, IRenderer& renderer, ParticleComponent& particles) {
    try {
        Transform* transform = mRegistry.tryGet<Transform>(entity);
        glm::vec3 center = transform ? transform->position : glm::vec3(0.0f);
        RenderableRef next = makeParticleRenderable(particles, center, mResourceManager, renderer, mHdrTarget.get());

        if (RenderableRef* old = mRegistry.tryGet<RenderableRef>(entity)) {
            if (old->renderable) old->renderable->onDestroy(renderer);
        }
        mRegistry.emplace<RenderableRef>(entity, std::move(next));
    } catch (const std::exception& e) {
        AELLO_LOG_WARNING("SceneViewportLayer",
                          "Particle emitter '{}' could not be loaded, leaving the previous "
                          "renderable in place: {}",
                          particles.emitter, e.what());
    }
}

void SceneViewportLayer::applySpriteRebuild(Entity entity, IRenderer& renderer, SpriteComponent& sprite) {
    try {
        auto materialAsset = mResourceManager.load<IMaterialAsset>(AssetId::fromString(sprite.materialPath));
        MaterialInstance material = materialAsset->instantiate(renderer, mHdrTarget.get());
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
    if (mesh.mesh.empty()) return;

    try {
        auto meshAsset = mResourceManager.load<IMeshAsset>(AssetId::fromString(mesh.mesh));

        Transform* transform = mRegistry.tryGet<Transform>(entity);
        glm::vec3 center = transform ? transform->position : glm::vec3(0.0f);
        glm::vec3 scale = transform ? transform->scale : glm::vec3(1.0f);
        glm::quat orientation = transform ? transform->orientation : glm::quat(1.0f, 0.0f, 0.0f, 0.0f);

        const bool multiSubmesh =
            not meshAsset->getSubmeshSpecs().empty() ||
            (meshAsset->getMaterialLibraryPath().has_value() && meshAsset->getMaterialNames().size() > 1);
        if (not multiSubmesh && mesh.material.empty()) return;

        std::shared_ptr<RMesh> renderable;
        std::shared_ptr<IPipeline> primaryPipeline;
        std::vector<std::shared_ptr<IPipeline>> submeshPipelines;
        if (multiSubmesh) {
            renderable = std::make_shared<RMesh>(meshAsset, mResourceManager, center, scale.x, 0.0f, mHdrTarget.get());
            renderable->setTransform(center, orientation, scale);
            renderable->onInit(renderer);
            submeshPipelines.reserve(renderable->getSubmeshCount());
            for (std::size_t i = 0; i < renderable->getSubmeshCount(); ++i) {
                submeshPipelines.push_back(renderable->getMaterial(i).pipeline);
            }
            primaryPipeline = renderable->getMaterial(0).pipeline;
        } else {
            auto materialAsset = mResourceManager.load<IMaterialAsset>(AssetId::fromString(mesh.material));
            renderable = std::make_shared<RMesh>(materialAsset, meshAsset, center, scale.x, 0.0f, mHdrTarget.get());
            renderable->setTransform(center, orientation, scale); // full 3D rotation + per-axis scale
            renderable->onInit(renderer);
            primaryPipeline = renderable->getMaterial().pipeline;
        }

        if (RenderableRef* old = mRegistry.tryGet<RenderableRef>(entity)) {
            if (old->renderable) old->renderable->onDestroy(renderer);
        }
        mRegistry.emplace<RenderableRef>(entity, renderable, primaryPipeline, std::move(submeshPipelines));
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

Entity SceneViewportLayer::addPrimitive(PrimitiveKind kind, PlaneAxis planeAxis) {
    const char* stem = primitiveStem(kind);
    const std::string meshId = std::string("mesh.") + stem;
    const std::string materialId = "material.primitive_lit";
    const std::string meshRef = std::string(1, AssetId::ceIdPrefix) + meshId;
    const std::string materialRef = std::string(1, AssetId::ceIdPrefix) + materialId;

    const std::filesystem::path& projectDir = mResourceManager.getBaseDirectory();
    if (not projectDir.empty()) {
        try {
            std::filesystem::path meshPath = projectDir / "models" / (std::string(stem) + ".obj");
            if (not std::filesystem::exists(meshPath)) {
                std::filesystem::create_directories(meshPath.parent_path());
                writePrimitiveObj(meshPath, kind);
            }
            mResourceManager.registerAsset(meshId, meshPath);

            std::filesystem::path materialPath = projectDir / "materials" / "primitive_lit.xml";
            if (not std::filesystem::exists(materialPath))
                createStarterMaterial(projectDir, "primitive_lit", mResourceManager);
            mResourceManager.registerAsset(materialId, materialPath);
        } catch (const std::exception& e) {
            AELLO_LOG_WARNING("SceneViewportLayer", "addPrimitive: asset setup failed ({}) - entity still created",
                              e.what());
        }
    }

    Entity entity = createEntity(stem);
    WorldEntityPlacement* placement = getPlacement(entity);

    auto add = [&]<typename T>(T value) {
        mRegistry.emplace<T>(entity, value);
        if (placement) placement->inlineEntity.set<T>(std::move(value));
    };

    Transform transform;
    if (kind == PrimitiveKind::Plane) {
        transform.scale = glm::vec3(10.0f);
        if (planeAxis == PlaneAxis::XY) {
            transform.orientation = glm::angleAxis(glm::radians(90.0f), glm::vec3(1.0f, 0.0f, 0.0f));
        } else if (planeAxis == PlaneAxis::YZ) {
            transform.orientation = glm::angleAxis(glm::radians(-90.0f), glm::vec3(0.0f, 0.0f, 1.0f));
        }
    } else {
        transform.position = glm::vec3(0.0f, 3.0f, 0.0f);
    }
    mRegistry.get<Transform>(entity) = transform;
    if (placement) placement->inlineEntity.transform = transform;

    add(MeshComponent{{}, meshRef, materialRef});
    if (kind == PrimitiveKind::Plane) {
        add(Physics::PlaneCollider{{}, glm::vec3(0.0f, 1.0f, 0.0f), 0.0f});
    } else if (kind == PrimitiveKind::Cube) {
        add(Physics::AABBCollider{{}, glm::vec3(0.5f)});
        add(Physics::RigidBody{});
    } else {
        add(Physics::SphereCollider{{}, 0.5f});
        add(Physics::RigidBody{});
    }

    queueRenderableRebuild(entity);
    markSceneDirty();
    markLightsDirty();
    return entity;
}

Entity SceneViewportLayer::addMeshEntity(const std::string& meshRef, const std::string& name) {
    Entity entity = createEntity(name);
    WorldEntityPlacement* placement = getPlacement(entity);

    MeshComponent mesh{{}, meshRef, ""};
    mRegistry.emplace<MeshComponent>(entity, mesh);
    if (placement) placement->inlineEntity.set<MeshComponent>(std::move(mesh));

    queueRenderableRebuild(entity);
    markSceneDirty();
    markLightsDirty();
    return entity;
}

Entity SceneViewportLayer::placePrefab(const std::string& prefabRef, IRenderer& renderer) {
    auto prefab = mResourceManager.load<IEntityAsset>(AssetId::fromString(prefabRef));
    Entity entity = prefab->instantiate(mRegistry, renderer, mHdrTarget.get());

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

    EntityData data = EntityData(placement->inlineEntity).named(stem);
    if (Transform* transform = mRegistry.tryGet<Transform>(entity)) data.at(*transform);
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

    placement->prefabPath = ProjectLayout::canonicalAssetRef(path, projectDir);
    placement->nameOverride = stem;
    placement->transformOverride = data.transform;
    placement->inlineEntity = EntityData{};
    markSceneDirty();
    return true;
}

} // namespace Aello::Edit
