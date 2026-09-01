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

#include <Aello/Serialization/ComponentRegistry.hpp>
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
            drawVec3AxisHeader(); // position/rotation/scale are all vec3 - label the columns once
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
        mScene->syncTransformToRenderable(entity);
        mScene->markLightsDirty();
        mScene->markSceneDirty();
    }

    if (isPrefab) {
        ImGui::Spacing();
        ImGui::TextDisabled("Components on this entity come from its prefab file - not editable here yet.");
    } else if (placement) {
        for (const ComponentRegistryEntry& entry : ComponentRegistry::instance().all()) {
            void* component = entry.tryGetLiveErased(registry, entity);
            if (not component) continue;

            // A component gets a hand-drawn override only if it needs more than
            // the generic reflected-field editor (Mesh/Sprite asset pickers) -
            // everything else, including any newly-added component, draws from
            // ComponentRegistryEntry::fields with no AelloEdit change.
            const ComponentDrawEntry* custom = ComponentDrawRegistry::instance().find(entry.type);

            ImGui::PushID(entry.displayLabel.c_str());
            if (ImGui::CollapsingHeader(entry.displayLabel.c_str(), ImGuiTreeNodeFlags_DefaultOpen)) {
                bool changed = custom ? custom->draw(component) : drawErasedFields(component, entry.fields);
                if (changed) {
                    entry.syncLiveToData(registry, entity, placement->inlineEntity);
                    if (custom) {
                        custom->onChanged(*mScene, entity);
                    } else {
                        mScene->markSceneDirty();
                        if (entry.affectsLighting) mScene->markLightsDirty();
                    }
                }
                if (ImGui::SmallButton("Remove")) {
                    entry.removeFrom(registry, entity, placement->inlineEntity);
                    if (custom && custom->onRemoved) custom->onRemoved(*mScene, entity);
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
                if (ImGui::MenuItem(entry.displayLabel.c_str())) {
                    entry.emplaceDefaultInto(registry, entity, placement->inlineEntity);
                    mScene->markLightsDirty();
                    mScene->markSceneDirty();
                }
            }
            ImGui::EndPopup();
        }
    }

    // An inline entity's mesh/material is edited through its Mesh component
    // above; a prefab-sourced renderable is defined by the prefab file and
    // isn't editable here yet.
    if (isPrefab && registry.tryGet<RenderableRef>(entity)) {
        ImGui::Spacing();
        ImGui::SeparatorText("Renderable");
        ImGui::TextDisabled("Defined by this entity's prefab file.");
    }
}

} // namespace Aello::Edit
