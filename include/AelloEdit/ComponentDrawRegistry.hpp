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

/// @brief ImGui drawing operations for a registered component type,
///        kept separate so AelloEngine never depends on ImGui. Keyed by
///        std::type_index to match ComponentRegistry entries for safe casting.
struct ComponentDrawEntry {
    std::type_index type;
    std::string label;             ///< CollapsingHeader text, e.g. "Point Light"
    bool (*draw)(void* component); ///< Returns true if a field changed this frame
    /// @brief Called after draw() returns true, with the edited entity
    void (*onChanged)(SceneViewportLayer&, Entity);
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
