/**
 * @file InspectorPanel.cpp
 * @author Shodan
 * @brief Reflection-driven property editor for the selected scene entity,
 *        embedded in ChromeLayer's unified left-side property panel
 * @version 0.3
 * @date 2026-08-30
 *
 * @copyright Copyright (c) 2026
 *
 */
#include "AelloEdit/Panels/InspectorPanel.hpp"

#include "AelloEdit/ComponentDrawRegistry.hpp"
#include "AelloEdit/ComponentInspectorDraw.hpp"
#include "AelloEdit/SceneViewportLayer.hpp"

#include <Aello/ECS/ComponentRegistry.hpp>
#include <Aello/ECS/Transform.hpp>
#include <Aello/Renderer/RenderableRef.hpp>

#include <imgui.h>

#include <cstring>

namespace Aello::Edit {

void InspectorPanel::drawContent() {
    if (not mScene || not mScene->hasWorldOpen()) {
        ImGui::TextDisabled("No world open.");
        return;
    }

    auto selected = mScene->getSelectedEntity();
    if (not selected) {
        ImGui::TextDisabled("No entity selected.");
        return;
    }

    Entity entity = *selected;
    Registry& registry = mScene->getRegistry();
    WorldEntityPlacement* placement = mScene->getPlacement(entity);
    bool isPrefab = placement && placement->prefabPath.has_value();

    if (placement) {
        // A prefab-referenced placement's display name lives in its own
        // nameOverride (the prefab file's own name isn't editable here); an
        // inline placement's is just its EntityData::name - see
        // SceneViewportLayer::getEntityLabel()'s own doc comment.
        std::string name = isPrefab ? placement->nameOverride.value_or("") : placement->inlineEntity.name;
        char buffer[256];
        std::strncpy(buffer, name.c_str(), sizeof(buffer) - 1);
        buffer[sizeof(buffer) - 1] = '\0';
        if (ImGui::InputText("Name", buffer, sizeof(buffer))) {
            if (isPrefab) {
                placement->nameOverride = std::string(buffer);
            } else {
                placement->inlineEntity.name = buffer;
            }
            mScene->markSceneDirty();
        }
        // Read-only - assigned once by the engine when the entity/placement was
        // first created (see generateId()), never user-editable
        ImGui::TextDisabled("ID: %llu", static_cast<unsigned long long>(placement->id));
        ImGui::Spacing();
    }

    if (Transform* transform = registry.tryGet<Transform>(entity)) {
        if (ImGui::CollapsingHeader("Transform", ImGuiTreeNodeFlags_DefaultOpen)) {
            if (drawComponentInspector(*transform)) {
                if (placement) {
                    if (isPrefab) {
                        placement->transformOverride = *transform;
                    } else {
                        placement->inlineEntity.transform = *transform;
                    }
                    mScene->markSceneDirty();
                }
                mScene->syncTransformToRenderable(entity);
                // A light's position/direction is derived from its Transform, so a
                // Transform edit has to re-run updateLightsFromRegistry() too.
                mScene->markLightsDirty();
            }
        }
    } else if (not isPrefab && ImGui::Button("Add Transform")) {
        registry.emplace<Transform>(entity, Transform{});
        if (placement) placement->inlineEntity.transform = Transform{};
        mScene->markSceneDirty();
    }

    if (isPrefab) {
        ImGui::Spacing();
        ImGui::TextDisabled("Components on this entity come from its prefab file - not editable here yet.");
    } else if (placement) {
        for (const ComponentRegistryEntry& entry : ComponentRegistry::instance().all()) {
            void* component = entry.tryGetLiveErased(registry, entity);
            if (not component) continue;

            const ComponentDrawEntry* drawEntry = ComponentDrawRegistry::instance().find(entry.type);
            if (not drawEntry) continue; // registered for data ops but no AelloEdit draw hookup yet

            ImGui::PushID(drawEntry->label.c_str());
            if (ImGui::CollapsingHeader(drawEntry->label.c_str(), ImGuiTreeNodeFlags_DefaultOpen)) {
                if (drawEntry->draw(component)) {
                    entry.syncLiveToData(registry, entity, placement->inlineEntity);
                    drawEntry->onChanged(*mScene, entity);
                }
                if (ImGui::SmallButton("Remove")) {
                    entry.removeFrom(registry, entity, placement->inlineEntity);
                    mScene->markLightsDirty();
                    mScene->markSceneDirty();
                }
            }
            ImGui::PopID();
        }

        ImGui::Spacing();
        if (ImGui::Button("Add Component...")) ImGui::OpenPopup("AddComponentPopup");
        if (ImGui::BeginPopup("AddComponentPopup")) {
            for (const ComponentRegistryEntry& entry : ComponentRegistry::instance().all()) {
                if (entry.hasLive(registry, entity)) continue; // already present
                const ComponentDrawEntry* drawEntry = ComponentDrawRegistry::instance().find(entry.type);
                if (not drawEntry) continue;
                if (ImGui::MenuItem(drawEntry->label.c_str())) {
                    entry.emplaceDefaultInto(registry, entity, placement->inlineEntity);
                    mScene->markLightsDirty();
                    mScene->markSceneDirty();
                }
            }
            ImGui::EndPopup();
        }
    }

    if (registry.tryGet<RenderableRef>(entity)) {
        ImGui::Spacing();
        ImGui::SeparatorText("Renderable");
        if (placement && not isPrefab && placement->inlineEntity.meshPath && placement->inlineEntity.materialPath) {
            ImGui::Text("Mesh: %s", placement->inlineEntity.meshPath->c_str());
            ImGui::Text("Material: %s", placement->inlineEntity.materialPath->c_str());
        } else {
            ImGui::TextDisabled("Mesh/material defined by this entity's prefab file.");
        }
        ImGui::TextDisabled("(Reassigning mesh/material isn't implemented yet.)");
    }
}

} // namespace Aello::Edit
