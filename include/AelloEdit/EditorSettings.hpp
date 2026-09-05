/**
 * @file EditorSettings.hpp
 * @author Shodan
 * @brief AelloEdit's own persisted preferences (Edit > Settings...)
 * @version 0.1
 * @date 2026-09-05
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include <cstddef>
#include <filesystem>
#include <vector>

namespace Aello::Edit {

/// @brief AelloEdit-wide preferences, independent of any open project
/// @details Persisted as a small `key=value` file (see load()/save()) next to
///          wherever ImGui drops its own `imgui.ini`. A global editor
///          preference, not project data.
/// @ingroup cpp_api
struct EditorSettings {
    /// @brief The most recentProjects a "File > Open Recent" submenu keeps
    static constexpr std::size_t ceMaxRecentProjects = 10;

    /// @brief Resources tab: include the editor's own auto-generated default
    ///        assets (Add Primitive meshes/material, unedited boilerplate
    ///        shaders) alongside project assets
    bool showResourceDefaults = false;

    /// @brief Project root directories opened via File > New/Open Project,
    ///        most-recently-opened first, capped at ceMaxRecentProjects; see
    ///        noteProjectOpened()
    std::vector<std::filesystem::path> recentProjects;

    /// @brief Load from disk, silently keeping defaults if the file is missing
    ///        or unreadable
    void load();

    /// @brief Save to disk
    void save() const;

    /// @brief Move `dir` to the front of recentProjects (removing any earlier
    ///        occurrence first), trim to ceMaxRecentProjects, and save()
    /// @param dir A project root that was just successfully opened
    void noteProjectOpened(const std::filesystem::path& dir);
};

} // namespace Aello::Edit
