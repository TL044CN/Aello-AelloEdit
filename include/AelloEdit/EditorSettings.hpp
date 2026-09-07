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

/// @brief Global editor preferences.
struct EditorSettings {
    /// @brief Maximum recent projects to track
    static constexpr std::size_t ceMaxRecentProjects = 10;

    /// @brief Show auto-generated default assets in the Resources panel
    bool showResourceDefaults = false;

    /// @brief Recently opened project root directories, most recent first
    std::vector<std::filesystem::path> recentProjects;

    /// @brief Load settings from disk, or use defaults if missing.
    void load();

    /// @brief Save settings to disk.
    void save() const;

    /// @brief Record a project as opened and save it to the recent projects list.
    /// @param dir Project root directory
    void noteProjectOpened(const std::filesystem::path& dir);
};

} // namespace Aello::Edit
