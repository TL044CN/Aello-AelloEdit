/**
 * @file ParticleComponentDraw.cpp
 * @author Shodan
 * @brief Implementation of the ParticleComponent inspector draw
 * @version 0.1
 * @date 2026-12-06
 *
 * @copyright Copyright (c) 2026
 *
 */
#include "AelloEdit/ParticleComponentDraw.hpp"

#include "AelloEdit/ComponentDrawRegistry.hpp"
#include "AelloEdit/Panels/ParticleEmitterPickerModal.hpp"
#include "AelloEdit/Panels/TexturePickerModal.hpp"
#include "AelloEdit/SceneViewportLayer.hpp"

#include <Aello/Core/Logger.hpp>
#include <Aello/Renderer/MeshComponent.hpp>
#include <Aello/Renderer/ParticleComponent.hpp>
#include <Aello/Renderer/PipelineDesc.hpp>
#include <Aello/Renderer/SpriteComponent.hpp>
#include <Aello/Resource/AssetId.hpp>
#include <Aello/Resource/IParticleEmitterAsset.hpp>
#include <Aello/Resource/ResourceManager.hpp>

#include <imgui.h>

#include <algorithm>
#include <filesystem>
#include <optional>
#include <set>
#include <string>
#include <utility>

namespace Aello::Edit {

namespace {

std::optional<std::pair<Entity, std::string>> gPickedEmitter;

/// @brief Emitter files that have changes in memory only
std::set<std::filesystem::path> gUnsavedEmitters;

void applyEmitterData(SceneViewportLayer& scene, IParticleEmitterAsset& asset, const ParticleEmitterData& data,
                      bool recreate) {
    try {
        asset.updateData(data);
        gUnsavedEmitters.insert(asset.getPath());
        if (recreate) scene.rebuildEmittersUsing(asset.getPath());
    } catch (const std::exception& e) {
        AELLO_LOG_WARNING("ParticleComponentDraw", "Could not change emitter {}: {}", asset.getPath().string(),
                          e.what());
    }
}

void drawTextureField(SceneViewportLayer& scene, const std::shared_ptr<IParticleEmitterAsset>& asset,
                      const ParticleEmitterData& data) {
    ImGui::TextUnformatted("Texture:");
    ImGui::SameLine();
    ImGui::TextDisabled("%s", data.texture.c_str());
    if (not ImGui::SmallButton("Select##EmitterTexture")) return;

    TexturePickerModal::request(scene.getResourceManager(), getComponentDrawProjectDirectory(), data.texture,
                                [&scene, asset](std::string value, bool isId) {
                                    if (value.empty()) return;
                                    ParticleEmitterData changed = *asset->getData();
                                    changed.texture = (isId ? "$" : "%") + value;
                                    applyEmitterData(scene, *asset, changed, true);
                                });
}

/// @brief Draws the values of an emitter asset, with Save and Revert
void drawEmitterAsset(SceneViewportLayer& scene, const std::shared_ptr<IParticleEmitterAsset>& asset) {
    ParticleEmitterData data = *asset->getData();
    bool changed = false;
    bool recreate = false;

    ImGui::TextDisabled("Shared by every entity that uses this file.");

    int mode = data.emissionMode == EmissionMode::Burst ? 1 : 0;
    if (ImGui::Combo("mode", &mode, "Continuous\0Burst\0")) {
        data.emissionMode = mode == 1 ? EmissionMode::Burst : EmissionMode::Continuous;
        changed = recreate = true;
    }
    if (data.emissionMode == EmissionMode::Burst) {
        int count = static_cast<int>(data.burstCount);
        if (ImGui::DragInt("burst count", &count, 1.0f, 0, 100000, "%d", ImGuiSliderFlags_AlwaysClamp)) {
            data.burstCount = static_cast<uint32_t>(count);
            changed = true;
        }
        if (ImGui::IsItemDeactivatedAfterEdit()) recreate = true;
    } else {
        changed |=
            ImGui::DragFloat("rate", &data.emissionRate, 0.5f, 0.0f, 100000.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
    }

    static int capacity = 0;
    static ImGuiID capacityOwner = 0;
    const ImGuiID capacityId = ImGui::GetID("max particles");
    if (capacityOwner != capacityId) capacity = static_cast<int>(data.maxParticles);
    ImGui::DragInt("max particles", &capacity, 1.0f, 1, 100000, "%d", ImGuiSliderFlags_AlwaysClamp);
    capacityOwner = ImGui::IsItemActive() ? capacityId : 0;
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        data.maxParticles = static_cast<uint32_t>(capacity);
        changed = recreate = true;
    }

    if (ImGui::DragFloatRange2("lifetime", &data.lifetimeMin, &data.lifetimeMax, 0.05f, 0.01f, 600.0f, "%.2f s",
                               nullptr, ImGuiSliderFlags_AlwaysClamp)) {
        data.lifetimeMax = std::max(data.lifetimeMin, data.lifetimeMax);
        changed = true;
    }
    changed |= ImGui::DragFloat3("spawn min", &data.spawnVolumeMin.x, 0.01f);
    changed |= ImGui::DragFloat3("spawn max", &data.spawnVolumeMax.x, 0.01f);
    changed |= ImGui::DragFloat3("velocity min", &data.velocityMin.x, 0.05f);
    changed |= ImGui::DragFloat3("velocity max", &data.velocityMax.x, 0.05f);
    changed |=
        ImGui::DragFloat("size start", &data.sizeStart, 0.01f, 0.0f, 1000.0f, "%.3f", ImGuiSliderFlags_AlwaysClamp);
    changed |= ImGui::DragFloat("size end", &data.sizeEnd, 0.01f, 0.0f, 1000.0f, "%.3f", ImGuiSliderFlags_AlwaysClamp);

    constexpr ImGuiColorEditFlags ceColorFlags = ImGuiColorEditFlags_Float | ImGuiColorEditFlags_HDR;
    changed |= ImGui::ColorEdit4("color start", &data.colorStart.x, ceColorFlags);
    changed |= ImGui::ColorEdit4("color end", &data.colorEnd.x, ceColorFlags);

    int blend = static_cast<int>(data.blendMode);
    if (ImGui::BeginCombo("blend", std::string(ceBlendModeNames[blend].first).c_str())) {
        for (const auto& [name, value] : ceBlendModeNames) {
            if (ImGui::Selectable(std::string(name).c_str(), value == data.blendMode)) {
                data.blendMode = value;
                changed = recreate = true;
            }
        }
        ImGui::EndCombo();
    }

    if (changed || recreate) applyEmitterData(scene, *asset, data, recreate);
    drawTextureField(scene, asset, data);

    const bool unsaved = gUnsavedEmitters.contains(asset->getPath());
    ImGui::BeginDisabled(not unsaved);
    if (ImGui::Button("Save emitter")) {
        try {
            asset->save(*asset->getData());
            gUnsavedEmitters.erase(asset->getPath());
        } catch (const std::exception& e) {
            AELLO_LOG_WARNING("ParticleComponentDraw", "Could not save emitter {}: {}", asset->getPath().string(),
                              e.what());
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Revert")) {
        try {
            asset->reload();
            gUnsavedEmitters.erase(asset->getPath());
            scene.rebuildEmittersUsing(asset->getPath());
        } catch (const std::exception& e) {
            AELLO_LOG_WARNING("ParticleComponentDraw", "Could not revert emitter {}: {}", asset->getPath().string(),
                              e.what());
        }
    }
    ImGui::EndDisabled();
    if (unsaved) {
        ImGui::SameLine();
        ImGui::TextDisabled("(not saved)");
    }
}

} // namespace

bool drawParticleComponent(void* componentPtr, SceneViewportLayer& scene, Entity entity) {
    auto& particles = *static_cast<ParticleComponent*>(componentPtr);
    bool changed = false;
    bool rebuild = false;

    if (gPickedEmitter && gPickedEmitter->first == entity) {
        particles.emitter = std::move(gPickedEmitter->second);
        gPickedEmitter.reset();
        changed = rebuild = true;
    }

    if (scene.getRegistry().tryGet<MeshComponent>(entity) || scene.getRegistry().tryGet<SpriteComponent>(entity)) {
        ImGui::TextWrapped("This entity shows its mesh or sprite. Use a separate entity for the emitter.");
    }

    ImGui::TextUnformatted("Emitter:");
    ImGui::SameLine();
    ImGui::TextDisabled("%s", particles.emitter.empty() ? "(none)" : particles.emitter.c_str());
    if (ImGui::SmallButton("Select##ParticleEmitter")) {
        ParticleEmitterPickerModal::request(getComponentDrawProjectDirectory() / "particle_emitters", particles.emitter,
                                            [entity](std::string picked) {
                                                gPickedEmitter.emplace(entity, std::move(picked));
                                            });
    }

    changed |= ImGui::Checkbox("enabled", &particles.enabled);
    changed |= ImGui::ColorEdit3("tint", &particles.tint.x);
    if (ImGui::Checkbox("hdr", &particles.hdr)) changed = rebuild = true;

    ImGui::BeginDisabled(particles.emitter.empty());
    if (ImGui::SmallButton("Restart")) rebuild = true;
    ImGui::EndDisabled();

    if (rebuild) scene.queueRenderableRebuild(entity);

    if (not particles.emitter.empty() && ImGui::TreeNode("Emitter asset")) {
        std::shared_ptr<IParticleEmitterAsset> asset;
        try {
            asset = scene.getResourceManager().load<IParticleEmitterAsset>(AssetId::fromString(particles.emitter));
        } catch (const std::exception& e) {
            ImGui::TextWrapped("Cannot load the emitter: %s", e.what());
        }
        if (asset) drawEmitterAsset(scene, asset);
        ImGui::TreePop();
    }

    return changed;
}

void onParticleChanged(SceneViewportLayer& scene, Entity /*entity*/) {
    scene.markSceneDirty();
}

void onParticleRemoved(SceneViewportLayer& scene, Entity entity) {
    scene.markSceneDirty();
    scene.queueRenderableRebuild(entity);
}

} // namespace Aello::Edit
