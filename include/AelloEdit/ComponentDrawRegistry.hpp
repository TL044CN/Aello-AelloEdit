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

/// @brief Custom ImGui draw override for a component type.
struct ComponentDrawEntry {
    std::type_index type;
    /// @brief Draw the component fields. Return true if changed this frame.
    ///        Receives the owning scene and entity for draws that need
    ///        sibling data (e.g. Collider "Fit to Mesh" needs MeshComponent).
    bool (*draw)(void* component, SceneViewportLayer& scene, Entity entity);
    /// @brief Called after draw() returns true.
    void (*onChanged)(SceneViewportLayer&, Entity);
    /// @brief Called after component removal, or nullptr if not needed.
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

/// @brief Register custom draw overrides for all component types.
void registerComponentDraws();

/// @brief Set the project directory for asset browsing in draw entries.
void setComponentDrawProjectDirectory(const std::filesystem::path& dir);

/// @brief Get the project directory for asset browsing.
const std::filesystem::path& getComponentDrawProjectDirectory();

} // namespace Aello::Edit
