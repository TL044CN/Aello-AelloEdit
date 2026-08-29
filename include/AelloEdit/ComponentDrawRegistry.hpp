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

#include <filesystem>
#include <string>
#include <typeindex>
#include <vector>

namespace Aello::Edit {

class SceneViewportLayer;

/// @brief One AELLO_REGISTER_COMPONENT'd type's ImGui drawing operations,
///        kept entirely separate from Aello::ComponentRegistry so AelloEngine
///        never depends on ImGui. Keyed by the same std::type_index every
///        Aello::ComponentRegistryEntry uses, so a
///        ComponentRegistryEntry::tryGetLiveErased() result can be safely
///        cast back to T* here - both registries are populated, for a given
///        T, by matched, hand-written registration calls (see
///        registerComponentDraws()), never derived independently.
struct ComponentDrawEntry {
    std::type_index type;
    std::string label;             ///< CollapsingHeader text, e.g. "Point Light"
    bool (*draw)(void* component); ///< Returns true if a field changed this frame
    /// @brief Called after draw() returns true
    void (*onChanged)(SceneViewportLayer&);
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

} // namespace Aello::Edit
