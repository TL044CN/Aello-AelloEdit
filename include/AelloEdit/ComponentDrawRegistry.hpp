/**
 * @file ComponentDrawRegistry.hpp
 * @author Shodan
 * @brief The ImGui-drawing half of Aello::ComponentRegistry
 * @version 0.1
 * @date 2026-08-30
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include <Aello/ECS/Entity.hpp>

#include <filesystem>
#include <string>
#include <typeindex>
#include <vector>

namespace Aello::Edit {

class SceneViewportLayer;

/// @brief A custom ImGui draw override for one component type whose generic
///        reflected-field editor isn't enough (e.g. a field that references
///        another asset and wants a "Select" picker button)
/// @details Kept separate from Aello::ComponentRegistry so AelloEngine never
///          depends on ImGui. Keyed by std::type_index. A component with no
///          entry here is drawn generically from ComponentRegistryEntry::fields.
/// @ingroup cpp_api
struct ComponentDrawEntry {
    std::type_index type;
    /// @brief Draws the component's fields; returns true if one changed this
    ///        frame. Gets the owning scene + entity for draws that need to act on
    ///        siblings (e.g. a collider's "Fit to Mesh" reads the MeshComponent).
    bool (*draw)(void* component, SceneViewportLayer& scene, Entity entity);
    /// @brief Called after draw() returns true, with the edited entity
    void (*onChanged)(SceneViewportLayer&, Entity);
    /// @brief Called after this component was removed from the entity; nullptr
    ///        if removal needs no viewport sync
    void (*onRemoved)(SceneViewportLayer&, Entity);
};

class ComponentDrawRegistry {
public:
    static ComponentDrawRegistry& instance();

    void add(ComponentDrawEntry entry);
    const ComponentDrawEntry* find(std::type_index type) const;

private:
    std::vector<ComponentDrawEntry> mEntries;
};

/// @brief Register every known component type's ImGui draw entry - call once,
///        before the first Inspector draw (see ChromeLayer's constructor)
void registerComponentDraws();

/// @brief Set the open project's root directory - used by draw entries that
///        browse project-relative assets (e.g. SpriteComponent's Select button)
void setComponentDrawProjectDirectory(const std::filesystem::path& dir);

/// @brief Get the directory set by setComponentDrawProjectDirectory()
const std::filesystem::path& getComponentDrawProjectDirectory();

} // namespace Aello::Edit
