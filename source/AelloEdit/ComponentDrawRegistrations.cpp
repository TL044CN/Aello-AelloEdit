/**
 * @file ComponentDrawRegistrations.cpp
 * @author Shodan
 * @brief Registers the few components whose Inspector draw needs more than the
 *        generic reflected-field editor - see registerComponentDraws()
 * @version 0.2
 * @date 2026-09-01
 *
 * @copyright Copyright (c) 2026
 *
 */
#include "AelloEdit/ComponentDrawRegistry.hpp"
#include "AelloEdit/ComponentInspectorDraw.hpp"
#include "AelloEdit/Panels/MaterialPickerModal.hpp"
#include "AelloEdit/Panels/MeshPickerModal.hpp"
#include "AelloEdit/SceneViewportLayer.hpp"

#include <Aello/Renderer/MeshComponent.hpp>
#include <Aello/Renderer/SpriteComponent.hpp>
#include <Aello/Resource/AssetId.hpp>

#include <Aello_Physics/Components/Colliders.hpp>

#include <imgui.h>

#include <string>
#include <typeindex>
#include <utility>

namespace Aello::Edit {

namespace {

/// @brief An asset reference with its "$"/"%" marker stripped, for display only -
///        the stored value keeps the marker (it's the canonical on-disk form)
const char* displayRef(const std::string& ref) {
    if (ref.empty()) return "(none)";
    return AssetId::hasReferencePrefix(ref) ? ref.c_str() + 1 : ref.c_str();
}

bool gSpriteMaterialJustPicked = false;

bool drawSpriteComponent(void* componentPtr, SceneViewportLayer& /*scene*/, Entity /*entity*/) {
    auto& sprite = *static_cast<SpriteComponent*>(componentPtr);
    bool changed = false;

    if (gSpriteMaterialJustPicked) {
        gSpriteMaterialJustPicked = false;
        changed = true;
    }

    ImGui::TextUnformatted("Material:");
    ImGui::SameLine();
    ImGui::TextDisabled("%s", displayRef(sprite.materialPath));
    if (ImGui::SmallButton("Select##SpriteMaterial")) {
        MaterialPickerModal::request(getComponentDrawProjectDirectory() / "materials", sprite.materialPath,
                                     [&sprite](std::string picked) {
                                         sprite.materialPath = std::move(picked);
                                         gSpriteMaterialJustPicked = true;
                                     });
    }

    if (drawField("size", sprite.size)) changed = true;
    if (ImGui::ColorEdit3("color", &sprite.color.x)) changed = true;
    if (drawField("flipX", sprite.flipX)) changed = true;

    return changed;
}

bool gMeshFieldJustPicked = false;

bool drawMeshComponent(void* componentPtr, SceneViewportLayer& /*scene*/, Entity /*entity*/) {
    auto& mesh = *static_cast<MeshComponent*>(componentPtr);
    bool changed = false;

    if (gMeshFieldJustPicked) {
        gMeshFieldJustPicked = false;
        changed = true;
    }

    ImGui::TextUnformatted("Mesh:");
    ImGui::SameLine();
    ImGui::TextDisabled("%s", displayRef(mesh.mesh));
    if (ImGui::SmallButton("Select##MeshMesh")) {
        MeshPickerModal::request(getComponentDrawProjectDirectory() / "models", mesh.mesh, [&mesh](std::string picked) {
            mesh.mesh = std::move(picked);
            gMeshFieldJustPicked = true;
        });
    }

    ImGui::TextUnformatted("Material:");
    ImGui::SameLine();
    ImGui::TextDisabled("%s", displayRef(mesh.material));
    if (ImGui::SmallButton("Select##MeshMaterial")) {
        MaterialPickerModal::request(getComponentDrawProjectDirectory() / "materials", mesh.material,
                                     [&mesh](std::string picked) {
                                         mesh.material = std::move(picked);
                                         gMeshFieldJustPicked = true;
                                     });
    }

    return changed;
}

void onRenderableChanged(SceneViewportLayer& scene, Entity entity) {
    scene.markSceneDirty();
    scene.queueRenderableRebuild(entity);
}

void onRenderableRemoved(SceneViewportLayer& scene, Entity entity) {
    scene.markSceneDirty();
    scene.queueRenderableRebuild(entity);
}

/// @brief Reflected fields (halfExtents/radius + offset) plus a button that
///        auto-sizes the collider to wrap the entity's mesh
template<typename Collider> bool drawCollider(void* componentPtr, SceneViewportLayer& scene, Entity entity) {
    bool changed = drawComponentInspector(*static_cast<Collider*>(componentPtr));
    if (ImGui::Button("Fit to Mesh")) {
        scene.fitColliderToMesh(entity);
        changed = true;
    }
    return changed;
}

void onColliderChanged(SceneViewportLayer& scene, Entity /*entity*/) {
    scene.markSceneDirty();
}

} // namespace

void registerComponentDraws() {
    ComponentDrawRegistry::instance().add(ComponentDrawEntry{
        std::type_index(typeid(SpriteComponent)), &drawSpriteComponent, &onRenderableChanged, &onRenderableRemoved});
    ComponentDrawRegistry::instance().add(ComponentDrawEntry{std::type_index(typeid(MeshComponent)), &drawMeshComponent,
                                                             &onRenderableChanged, &onRenderableRemoved});
    ComponentDrawRegistry::instance().add(ComponentDrawEntry{std::type_index(typeid(Physics::AABBCollider)),
                                                             &drawCollider<Physics::AABBCollider>, &onColliderChanged,
                                                             nullptr});
    ComponentDrawRegistry::instance().add(ComponentDrawEntry{std::type_index(typeid(Physics::OBBCollider)),
                                                             &drawCollider<Physics::OBBCollider>, &onColliderChanged,
                                                             nullptr});
    ComponentDrawRegistry::instance().add(ComponentDrawEntry{std::type_index(typeid(Physics::SphereCollider)),
                                                             &drawCollider<Physics::SphereCollider>, &onColliderChanged,
                                                             nullptr});
}

} // namespace Aello::Edit
