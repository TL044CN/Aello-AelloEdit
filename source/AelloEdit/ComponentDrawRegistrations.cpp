/**
 * @file ComponentDrawRegistrations.cpp
 * @author Shodan
 * @brief Registers every known component type's ImGui draw entry into
 *        ComponentDrawRegistry - see registerComponentDraws()
 * @version 0.1
 * @date 2026-08-30
 *
 * @copyright Copyright (c) 2026
 *
 */
#include "AelloEdit/ComponentDrawRegistry.hpp"
#include "AelloEdit/ComponentInspectorDraw.hpp"
#include "AelloEdit/SceneViewportLayer.hpp"

#include <Aello/Renderer/LightComponents.hpp>
#include <Aello/Renderer/SpriteComponent.hpp>
#include <Aello_Physics/Components/Colliders.hpp>
#include <Aello_Physics/Components/RigidBody.hpp>

#include <typeindex>
#include <utility>

namespace Aello::Edit {

namespace {

template<Reflected T> bool drawErased(void* component) {
    return drawComponentInspector(*static_cast<T*>(component));
}

void markSceneOnly(SceneViewportLayer& scene) {
    scene.markSceneDirty();
}

void markLightsAndScene(SceneViewportLayer& scene) {
    scene.markLightsDirty();
    scene.markSceneDirty();
}

template<Reflected T> void registerDraw(std::string label, void (*onChanged)(SceneViewportLayer&)) {
    ComponentDrawRegistry::instance().add(
        ComponentDrawEntry{std::type_index(typeid(T)), std::move(label), &drawErased<T>, onChanged});
}

} // namespace

void registerComponentDraws() {
    registerDraw<DirectionalLightComponent>("Directional Light", &markLightsAndScene);
    registerDraw<PointLightComponent>("Point Light", &markLightsAndScene);
    registerDraw<SpotLightComponent>("Spot Light", &markLightsAndScene);
    registerDraw<SpriteComponent>("Sprite", &markSceneOnly);
    registerDraw<Aello::Physics::RigidBody>("Rigid Body", &markSceneOnly);
    registerDraw<Aello::Physics::SphereCollider>("Sphere Collider", &markSceneOnly);
    registerDraw<Aello::Physics::AABBCollider>("AABB Collider", &markSceneOnly);
    registerDraw<Aello::Physics::OBBCollider>("OBB Collider", &markSceneOnly);
    registerDraw<Aello::Physics::PlaneCollider>("Plane Collider", &markSceneOnly);
}

} // namespace Aello::Edit
