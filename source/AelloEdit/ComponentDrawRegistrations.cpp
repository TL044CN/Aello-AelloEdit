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
#include "AelloEdit/Panels/AudioPickerModal.hpp"
#include "AelloEdit/Panels/MaterialPickerModal.hpp"
#include "AelloEdit/Panels/MeshPickerModal.hpp"
#include "AelloEdit/SceneViewportLayer.hpp"

#include <Aello/Audio/AudioComponent.hpp>
#include <Aello/Camera/CameraControllerComponents.hpp>
#include <Aello/ECS/EntityIdComponent.hpp>
#include <Aello/ECS/NameComponent.hpp>
#include <Aello/Renderer/MeshComponent.hpp>
#include <Aello/Renderer/SpriteComponent.hpp>
#include <Aello/Resource/AssetId.hpp>

#include <Aello_Physics/Components/Colliders.hpp>

#ifdef AELLO_EDIT_HAS_SCRIPTING
#include "AelloEdit/Panels/ScriptPickerModal.hpp"

#include <Aello_Script/Native/BehaviorRegistry.hpp>
#include <Aello_Script/ScriptComponent.hpp>
#endif

#include <imgui.h>

#include <array>
#include <cstring>
#include <filesystem>
#include <string>
#include <string_view>
#include <system_error>
#include <typeindex>
#include <utility>
#include <vector>

namespace Aello::Edit {

namespace {

/// @brief An asset reference with its "$"/"%" marker stripped, for display only -
///        the stored value keeps the marker (it's the canonical on-disk form)
const char* displayRef(const std::string& ref) {
    if (ref.empty()) return "(none)";
    return AssetId::hasReferencePrefix(ref) ? ref.c_str() + 1 : ref.c_str();
}

/// @brief Whether a MeshComponent's mesh ref points at a native `.mesh.xml`
///        (which binds its own per-submesh materials, so the component's
///        Material field is unused)
/// @param ref The MeshComponent::mesh value ("$mesh.x" / "%path" / a raw path)
/// @return True if a `models/<stem>.mesh.xml` backs that reference
bool meshRefIsManifest(const std::string& ref) {
    if (ref.ends_with(".mesh.xml")) return true;
    if (ref.empty()) return false;

    std::string stem;
    if (ref.starts_with("$mesh.")) {
        stem = ref.substr(std::string_view("$mesh.").size());
    } else {
        std::string bare = AssetId::hasReferencePrefix(ref) ? ref.substr(1) : ref;
        stem = std::filesystem::path(bare).stem().string();
    }
    if (stem.empty()) return false;

    std::error_code ec;
    return std::filesystem::exists(getComponentDrawProjectDirectory() / "models" / (stem + ".mesh.xml"), ec);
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

    if (meshRefIsManifest(mesh.mesh)) {
        ImGui::TextUnformatted("Material:");
        ImGui::SameLine();
        ImGui::TextDisabled("(per submesh, from the mesh)");
    } else {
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
    }

    return changed;
}

bool gAudioClipJustPicked = false;

bool drawAudioComponent(void* componentPtr, SceneViewportLayer& /*scene*/, Entity /*entity*/) {
    auto& audio = *static_cast<AudioComponent*>(componentPtr);
    bool changed = false;

    if (gAudioClipJustPicked) {
        gAudioClipJustPicked = false;
        changed = true;
    }

    ImGui::TextUnformatted("Clip:");
    ImGui::SameLine();
    ImGui::TextDisabled("%s", displayRef(audio.clip));
    if (ImGui::SmallButton("Select##AudioClip")) {
        AudioPickerModal::request(getComponentDrawProjectDirectory() / "audio", audio.clip,
                                  [&audio](std::string picked) {
                                      audio.clip = std::move(picked);
                                      gAudioClipJustPicked = true;
                                  });
    }

    if (drawField("volume", audio.volume)) changed = true;
    if (drawField("loop", audio.loop)) changed = true;
    if (drawField("playOnStart", audio.playOnStart)) changed = true;

    return changed;
}

void onAudioChanged(SceneViewportLayer& scene, Entity /*entity*/) {
    scene.markSceneDirty();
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

/// @brief An entity-reference combo storing/resolving by persistent id (see
///        EntityIdComponent.hpp): lists every scene entity, labeled by its
///        Name component if it has one, else "Entity #<id>". Shared by
///        ScriptComponent's EntityRef properties and the camera controller
///        components' "target" field.
/// @param label The combo's ImGui label/id
/// @param targetId The stored, stringified persistent id; written on pick
/// @param scene Where to read the open world's live entities/registry from
/// @return True if a different entity was picked
bool drawEntityRefCombo(const char* label, std::string& targetId, SceneViewportLayer& scene) {
    std::string preview = "(none)";
    if (not targetId.empty()) {
        preview = "#" + targetId; // fallback if the id doesn't resolve to a scene entity below
        Id currentId = 0;
        try {
            currentId = static_cast<Id>(std::stoull(targetId));
        } catch (const std::exception&) {
        }
        if (currentId != 0) {
            Entity currentEntity = findEntityById(scene.getRegistry(), currentId);
            if (not currentEntity.isNull()) {
                NameComponent* named = scene.getRegistry().tryGet<NameComponent>(currentEntity);
                preview = named ? named->name : ("Entity #" + targetId);
            }
        }
    }

    bool changed = false;
    if (ImGui::BeginCombo(label, preview.c_str())) {
        for (Entity candidate : scene.getEntities()) {
            EntityIdComponent* idComponent = scene.getRegistry().tryGet<EntityIdComponent>(candidate);
            if (not idComponent) continue;

            std::string candidateId = std::to_string(idComponent->id);
            NameComponent* named = scene.getRegistry().tryGet<NameComponent>(candidate);
            std::string entityLabel = named ? named->name : ("Entity #" + candidateId);

            if (ImGui::Selectable(entityLabel.c_str(), candidateId == targetId)) {
                targetId = candidateId;
                changed = true;
            }
        }
        ImGui::EndCombo();
    }
    return changed;
}

/// @brief Like the generic reflected-string-field editor, but rejects a value
///        that collides with another entity's Name component: Query.ByName()
///        (the C# scripting API) only ever resolves the first match, so a
///        duplicate name would silently make the second entity unreachable
///        by name from a script
bool drawNameComponent(void* componentPtr, SceneViewportLayer& scene, Entity entity) {
    auto& component = *static_cast<NameComponent*>(componentPtr);
    std::string edited = component.name;
    if (not drawField<std::string>("name", edited)) return false;

    for (Entity candidate : scene.getEntities()) {
        if (candidate == entity) continue;
        const NameComponent* other = scene.getRegistry().tryGet<NameComponent>(candidate);
        if (other && other->name == edited) {
            ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "\"%s\" is already in use by another entity",
                               edited.c_str());
            return false;
        }
    }

    component.name = edited;
    return true;
}

void onNameChanged(SceneViewportLayer& scene, Entity /*entity*/) {
    scene.markSceneDirty();
}

bool drawOrbitCameraControllerComponent(void* componentPtr, SceneViewportLayer& scene, Entity /*entity*/) {
    auto& component = *static_cast<OrbitCameraControllerComponent*>(componentPtr);
    bool changed = drawEntityRefCombo("target", component.target, scene);
    if (drawField<float>("distance", component.distance)) changed = true;
    if (drawField<float>("yaw", component.yaw)) changed = true;
    if (drawField<float>("pitch", component.pitch)) changed = true;
    return changed;
}

bool drawThirdPersonCameraControllerComponent(void* componentPtr, SceneViewportLayer& scene, Entity /*entity*/) {
    auto& component = *static_cast<ThirdPersonCameraControllerComponent*>(componentPtr);
    bool changed = drawEntityRefCombo("target", component.target, scene);
    if (drawField<float>("distance", component.distance)) changed = true;
    if (drawField<float>("yaw", component.yaw)) changed = true;
    if (drawField<float>("pitch", component.pitch)) changed = true;
    return changed;
}

void onCameraControllerChanged(SceneViewportLayer& scene, Entity /*entity*/) {
    scene.markSceneDirty();
}

#ifdef AELLO_EDIT_HAS_SCRIPTING
bool gScriptFieldJustPicked = false;

/// @brief A ScriptProperty's value, freshly defaulted for `type`, used both
///        for a newly-authored property and to reset one whose stored type no
///        longer matches its script's current field type (the script was
///        edited/recompiled with a different type under the same field name)
Script::ScriptProperty::ValueType defaultPropertyValue(Script::ScriptPropertyType type) {
    switch (type) {
    case Script::ScriptPropertyType::Bool:
        return false;
    case Script::ScriptPropertyType::Int:
        return 0;
    case Script::ScriptPropertyType::Float:
        return 0.0f;
    case Script::ScriptPropertyType::String:
    case Script::ScriptPropertyType::EntityRef:
        return std::string();
    case Script::ScriptPropertyType::Vector3:
        return glm::vec3(0.0f);
    }
    return {};
}

/// @brief The value a freshly-seen property starts at: the script field's own
///        C# default when the managed side reported one, otherwise the type's zero
Script::ScriptProperty::ValueType seedValue(const Script::PropertyDescriptor& descriptor) {
    if (descriptor.defaultValue.empty()) return defaultPropertyValue(descriptor.type);
    return Script::scriptPropertyValueFromString(descriptor.type, descriptor.defaultValue);
}

/// @brief Find `component.properties`' entry named `descriptor.name`, appending
///        one seeded with the script field's C# default if there isn't one yet,
///        and re-seeding it if its stored type drifted from `descriptor.type`.
///        An existing same-type entry keeps its authored value.
Script::ScriptProperty& findOrCreateProperty(Script::ScriptComponent& component,
                                             const Script::PropertyDescriptor& descriptor) {
    for (Script::ScriptProperty& property : component.properties) {
        if (property.name != descriptor.name) continue;
        if (property.type != descriptor.type) {
            property.type = descriptor.type;
            property.value = seedValue(descriptor);
        }
        return property;
    }

    Script::ScriptProperty property;
    property.name = descriptor.name;
    property.type = descriptor.type;
    property.value = seedValue(descriptor);
    component.properties.push_back(std::move(property));
    return component.properties.back();
}

/// @brief One widget per [Parameter] field the current script declares -
///        native behaviors and a script name with no CoreCLR descriptors both
///        just draw nothing
bool drawScriptProperties(Script::ScriptComponent& component, SceneViewportLayer& scene) {
    if (component.script.empty()) return false;
    std::vector<Script::PropertyDescriptor> descriptors = scene.scriptPropertyDescriptors(component.script);
    if (descriptors.empty()) return false;

    bool changed = false;
    ImGui::Separator();
    ImGui::TextUnformatted("Properties:");
    for (const Script::PropertyDescriptor& descriptor : descriptors) {
        Script::ScriptProperty& property = findOrCreateProperty(component, descriptor);
        ImGui::PushID(descriptor.name.c_str());

        switch (descriptor.type) {
        case Script::ScriptPropertyType::Bool: {
            bool value = std::get<bool>(property.value);
            if (ImGui::Checkbox(descriptor.name.c_str(), &value)) {
                property.value = value;
                changed = true;
            }
            break;
        }
        case Script::ScriptPropertyType::Int: {
            int value = std::get<int>(property.value);
            if (ImGui::DragInt(descriptor.name.c_str(), &value)) {
                property.value = value;
                changed = true;
            }
            break;
        }
        case Script::ScriptPropertyType::Float: {
            float value = std::get<float>(property.value);
            if (ImGui::DragFloat(descriptor.name.c_str(), &value, 0.1f)) {
                property.value = value;
                changed = true;
            }
            break;
        }
        case Script::ScriptPropertyType::String: {
            const std::string& current = std::get<std::string>(property.value);
            std::array<char, 256> buffer{};
            std::size_t n = std::min(current.size(), buffer.size() - 1);
            std::memcpy(buffer.data(), current.data(), n);
            if (ImGui::InputText(descriptor.name.c_str(), buffer.data(), buffer.size())) {
                property.value = std::string(buffer.data());
                changed = true;
            }
            break;
        }
        case Script::ScriptPropertyType::Vector3: {
            glm::vec3 value = std::get<glm::vec3>(property.value);
            if (ImGui::DragFloat3(descriptor.name.c_str(), &value.x, 0.1f)) {
                property.value = value;
                changed = true;
            }
            break;
        }
        case Script::ScriptPropertyType::EntityRef: {
            std::string current = std::get<std::string>(property.value);
            if (drawEntityRefCombo(descriptor.name.c_str(), current, scene)) {
                property.value = current;
                changed = true;
            }
            break;
        }
        }

        ImGui::PopID();
    }
    return changed;
}

/// @brief A Select button opening ScriptPickerModal (browses the project's
///        scripts/*.cs files), a combo of already-known behavior names
///        (native builtins have no file to pick from, only a BehaviorRegistry
///        name), and, for a managed script, one widget per [Parameter] field
bool drawScriptComponent(void* componentPtr, SceneViewportLayer& scene, Entity /*entity*/) {
    auto& component = *static_cast<Script::ScriptComponent*>(componentPtr);
    bool changed = false;

    if (gScriptFieldJustPicked) {
        gScriptFieldJustPicked = false;
        changed = true;
    }

    ImGui::TextUnformatted("Script:");
    ImGui::SameLine();
    ImGui::TextDisabled("%s", component.script.empty() ? "(none)" : component.script.c_str());
    if (ImGui::SmallButton("Select##Script")) {
        ScriptPickerModal::request(getComponentDrawProjectDirectory() / "scripts", component.script,
                                   [&component](std::string picked) {
                                       component.script = std::move(picked);
                                       gScriptFieldJustPicked = true;
                                   });
    }

    const char* preview = component.script.empty() ? "(pick a behavior)" : component.script.c_str();
    if (ImGui::BeginCombo("##scriptcombo", preview)) {
        for (const std::string& name : scene.scriptBehaviorNames()) {
            if (ImGui::Selectable(name.c_str(), name == component.script)) {
                component.script = name;
                changed = true;
            }
        }
        ImGui::EndCombo();
    }

    if (drawScriptProperties(component, scene)) changed = true;

    return changed;
}

void onScriptChanged(SceneViewportLayer& scene, Entity /*entity*/) {
    scene.markSceneDirty();
}
#endif

} // namespace

void registerComponentDraws() {
    ComponentDrawRegistry::instance().add(
        ComponentDrawEntry{std::type_index(typeid(NameComponent)), &drawNameComponent, &onNameChanged, nullptr});
    ComponentDrawRegistry::instance().add(ComponentDrawEntry{
        std::type_index(typeid(SpriteComponent)), &drawSpriteComponent, &onRenderableChanged, &onRenderableRemoved});
    ComponentDrawRegistry::instance().add(ComponentDrawEntry{std::type_index(typeid(MeshComponent)), &drawMeshComponent,
                                                             &onRenderableChanged, &onRenderableRemoved});
    ComponentDrawRegistry::instance().add(
        ComponentDrawEntry{std::type_index(typeid(AudioComponent)), &drawAudioComponent, &onAudioChanged, nullptr});
    ComponentDrawRegistry::instance().add(ComponentDrawEntry{std::type_index(typeid(Physics::AABBCollider)),
                                                             &drawCollider<Physics::AABBCollider>, &onColliderChanged,
                                                             nullptr});
    ComponentDrawRegistry::instance().add(ComponentDrawEntry{std::type_index(typeid(Physics::OBBCollider)),
                                                             &drawCollider<Physics::OBBCollider>, &onColliderChanged,
                                                             nullptr});
    ComponentDrawRegistry::instance().add(ComponentDrawEntry{std::type_index(typeid(Physics::SphereCollider)),
                                                             &drawCollider<Physics::SphereCollider>, &onColliderChanged,
                                                             nullptr});
    ComponentDrawRegistry::instance().add(ComponentDrawEntry{std::type_index(typeid(OrbitCameraControllerComponent)),
                                                             &drawOrbitCameraControllerComponent,
                                                             &onCameraControllerChanged, nullptr});
    ComponentDrawRegistry::instance().add(
        ComponentDrawEntry{std::type_index(typeid(ThirdPersonCameraControllerComponent)),
                           &drawThirdPersonCameraControllerComponent, &onCameraControllerChanged, nullptr});
#ifdef AELLO_EDIT_HAS_SCRIPTING
    ComponentDrawRegistry::instance().add(ComponentDrawEntry{std::type_index(typeid(Script::ScriptComponent)),
                                                             &drawScriptComponent, &onScriptChanged, nullptr});
#endif
}

} // namespace Aello::Edit
