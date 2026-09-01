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

#include <imgui.h>

#include <typeindex>
#include <utility>

namespace Aello::Edit {

namespace {

// Set by the material picker's callback, which fires from MaterialPickerModal::draw()
// - called earlier in the frame than drawSpriteComponent() itself (see
// ChromeLayer::onRender()) - so drawSpriteComponent() can't detect the pick
// via its own same-frame widget interactions. Consumed (and cleared) on the
// very next drawSpriteComponent() call, which is always the entity the picker
// was opened from (only one entity's Inspector - and one picker - can be
// active at a time).
bool gSpriteMaterialJustPicked = false;

// Hand-drawn instead of going through drawErasedFields(): materialPath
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

// Also rebuilds the entity's live RenderableRef, so a newly-picked mesh/material
// actually shows up in the viewport (not just in the saved file) - see
// SceneViewportLayer::queueRenderableRebuild()'s own doc comment. The generic
// path (non-override components) only marks the scene dirty.
void onRenderableChanged(SceneViewportLayer& scene, Entity entity) {
    scene.markSceneDirty();
    scene.queueRenderableRebuild(entity);
}

// The component (SpriteComponent / MeshComponent) is already gone by the time
// this runs - the queued rebuild finds neither renderable component on the
// entity and tears the stale RenderableRef down instead (see
// SceneViewportLayer::applyRenderableRebuild()).
void onRenderableRemoved(SceneViewportLayer& scene, Entity entity) {
    scene.markSceneDirty();
    scene.queueRenderableRebuild(entity);
}

} // namespace

void registerComponentDraws() {
    ComponentDrawRegistry::instance().add(ComponentDrawEntry{
        std::type_index(typeid(SpriteComponent)), &drawSpriteComponent, &onRenderableChanged, &onRenderableRemoved});
    ComponentDrawRegistry::instance().add(ComponentDrawEntry{std::type_index(typeid(MeshComponent)), &drawMeshComponent,
                                                             &onRenderableChanged, &onRenderableRemoved});
}

} // namespace Aello::Edit
