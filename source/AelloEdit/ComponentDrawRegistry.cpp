/**
 * @file ComponentDrawRegistry.cpp
 * @author Shodan
 * @brief Implementation of ComponentDrawRegistry
 * @version 0.1
 * @date 2026-08-30
 *
 * @copyright Copyright (c) 2026
 *
 */
#include "AelloEdit/ComponentDrawRegistry.hpp"

namespace Aello::Edit {

ComponentDrawRegistry& ComponentDrawRegistry::instance() {
    static ComponentDrawRegistry registry;
    return registry;
}

void ComponentDrawRegistry::add(ComponentDrawEntry entry) {
    mEntries.push_back(std::move(entry));
}

const ComponentDrawEntry* ComponentDrawRegistry::find(std::type_index type) const {
    for (const ComponentDrawEntry& entry : mEntries) {
        if (entry.type == type) return &entry;
    }
    return nullptr;
}

namespace {
std::filesystem::path gProjectDirectory;
} // namespace

void setComponentDrawProjectDirectory(const std::filesystem::path& dir) {
    gProjectDirectory = dir;
}

const std::filesystem::path& getComponentDrawProjectDirectory() {
    return gProjectDirectory;
}

} // namespace Aello::Edit
