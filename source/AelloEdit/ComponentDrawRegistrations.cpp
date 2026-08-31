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
#include "AelloEdit/Panels/MaterialPickerModal.hpp"
#include "AelloEdit/Panels/MeshPickerModal.hpp"
#include "AelloEdit/SceneViewportLayer.hpp"

#include <Aello/Renderer/LightComponents.hpp>
#include <Aello/Renderer/MeshComponent.hpp>
#include <Aello/Renderer/SpriteComponent.hpp>
#include <Aello_Physics/Components/Colliders.hpp>
#include <Aello_Physics/Components/RigidBody.hpp>

#include <imgui.h>

#include <typeindex>
#include <utility>

namespace Aello::Edit {

namespace {

template<Reflected T> bool drawErased(void* component) {
    return drawComponentInspector(*static_cast<T*>(component));
}

// Set by the material picker's callback, which fires from MaterialPickerModal::draw()
// - called earlier in the frame than drawSpriteComponent() itself (see
// ChromeLayer::onRender()) - so drawSpriteComponent() can't detect the pick
// via its own same-frame widget interactions. Consumed (and cleared) on the
// very next drawSpriteComponent() call, which is always the entity the picker
// was opened from (only one entity's Inspector - and one picker - can be
// active at a time).
bool gSpriteMaterialJustPicked = false;

// Hand-drawn instead of going through drawComponentInspector(): materialPath
// references another asset, so it gets a "Select" button (MaterialPickerModal)
// instead of a plain drawField<std::string> text box - see that modal's own
// doc comment on why a raw path/asset ID typed in by hand is still accepted.
bool drawSpriteComponent(void* componentPtr) {
    auto& sprite = *static_cast<SpriteComponent*>(componentPtr);
    bool changed = false;

    if (gSpriteMaterialJustPicked) {
        gSpriteMaterialJustPicked = false;
        changed = true;
    }

    ImGui::TextUnformatted("Material:");
    ImGui::SameLine();
    ImGui::TextDisabled("%s", sprite.materialPath.empty() ? "(none)" : sprite.materialPath.c_str());
    if (ImGui::SmallButton("Select##SpriteMaterial")) {
        MaterialPickerModal::request(getComponentDrawProjectDirectory() / "materials", sprite.materialPath,
                                     [&sprite](std::string picked) {
                                         sprite.materialPath = std::move(picked);
                                         gSpriteMaterialJustPicked = true;
                                     });
    }

    if (drawField("size", sprite.size)) changed = true;
    // A vertex-colour tint the sprite's shader multiplies into its albedo -
    // shown as a swatch, not a raw float3.
    if (ImGui::ColorEdit3("color", &sprite.color.x)) changed = true;
    if (drawField("flipX", sprite.flipX)) changed = true;

    return changed;
}

// Same picker-fires-earlier-than-draw dance as gSpriteMaterialJustPicked - both
// the mesh and the material pick route through here.
bool gMeshFieldJustPicked = false;

// Hand-drawn: both fields reference another asset, so each gets a "Select"
// button (MeshPickerModal / MaterialPickerModal) instead of a plain text box.
bool drawMeshComponent(void* componentPtr) {
    auto& mesh = *static_cast<MeshComponent*>(componentPtr);
    bool changed = false;

    if (gMeshFieldJustPicked) {
        gMeshFieldJustPicked = false;
        changed = true;
    }

    ImGui::TextUnformatted("Mesh:");
    ImGui::SameLine();
    ImGui::TextDisabled("%s", mesh.mesh.empty() ? "(none)" : mesh.mesh.c_str());
    if (ImGui::SmallButton("Select##MeshMesh")) {
        MeshPickerModal::request(getComponentDrawProjectDirectory() / "models", mesh.mesh, [&mesh](std::string picked) {
            mesh.mesh = std::move(picked);
            gMeshFieldJustPicked = true;
        });
    }

    ImGui::TextUnformatted("Material:");
    ImGui::SameLine();
    ImGui::TextDisabled("%s", mesh.material.empty() ? "(none)" : mesh.material.c_str());
    if (ImGui::SmallButton("Select##MeshMaterial")) {
        MaterialPickerModal::request(getComponentDrawProjectDirectory() / "materials", mesh.material,
                                     [&mesh](std::string picked) {
                                         mesh.material = std::move(picked);
                                         gMeshFieldJustPicked = true;
                                     });
    }

    return changed;
}

void markSceneOnly(SceneViewportLayer& scene, Entity /*entity*/) {
    scene.markSceneDirty();
}

void markLightsAndScene(SceneViewportLayer& scene, Entity /*entity*/) {
    scene.markLightsDirty();
    scene.markSceneDirty();
}

// Also rebuilds the entity's live RenderableRef, so a newly-picked material
// actually shows up in the viewport (not just in the saved file) - see
// SceneViewportLayer::queueRenderableRebuild()'s own doc comment.
void onSpriteChanged(SceneViewportLayer& scene, Entity entity) {
    scene.markSceneDirty();
    scene.queueRenderableRebuild(entity);
}

void onMeshChanged(SceneViewportLayer& scene, Entity entity) {
    scene.markSceneDirty();
    scene.queueRenderableRebuild(entity);
}

template<Reflected T> void registerDraw(std::string label, void (*onChanged)(SceneViewportLayer&, Entity)) {
    ComponentDrawRegistry::instance().add(
        ComponentDrawEntry{std::type_index(typeid(T)), std::move(label), &drawErased<T>, onChanged});
}

} // namespace

void registerComponentDraws() {
    registerDraw<DirectionalLightComponent>("Directional Light", &markLightsAndScene);
    registerDraw<PointLightComponent>("Point Light", &markLightsAndScene);
    registerDraw<SpotLightComponent>("Spot Light", &markLightsAndScene);
    ComponentDrawRegistry::instance().add(
        ComponentDrawEntry{std::type_index(typeid(SpriteComponent)), "Sprite", &drawSpriteComponent, &onSpriteChanged});
    ComponentDrawRegistry::instance().add(
        ComponentDrawEntry{std::type_index(typeid(MeshComponent)), "Mesh", &drawMeshComponent, &onMeshChanged});
    registerDraw<Aello::Physics::RigidBody>("Rigid Body", &markSceneOnly);
    registerDraw<Aello::Physics::SphereCollider>("Sphere Collider", &markSceneOnly);
    registerDraw<Aello::Physics::AABBCollider>("AABB Collider", &markSceneOnly);
    registerDraw<Aello::Physics::OBBCollider>("OBB Collider", &markSceneOnly);
    registerDraw<Aello::Physics::PlaneCollider>("Plane Collider", &markSceneOnly);
}

} // namespace Aello::Edit
