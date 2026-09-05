/**
 * @file WorldsPanel.hpp
 * @author Shodan
 * @brief Panel listing the current project's world files
 * @version 0.1
 * @date 2026-08-29
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace Aello {

class ResourceManager;

} // namespace Aello

namespace Aello::Edit {

/// @brief Browses this project's *.world.xml files, split out from ResourceBrowserPanel
///        into its own dockable window
/// @ingroup cpp_api
class WorldsPanel {
private:
    struct Row {
        std::string caption;
        std::filesystem::path path; ///< Always set, even for an already-loaded row
    };

    ResourceManager& mResourceManager;
    std::filesystem::path mProjectDir;

    std::vector<Row> mLoadedRows;
    std::vector<Row> mUnloadedRows;

    /// @brief Called when a row's Edit button is clicked (after Load, for a
    ///        previously-unloaded row)
    std::function<void(const std::filesystem::path&)> mOnWorldSelected;

    /// @brief Called just before a world file is deleted, with its path - lets
    ///        the owner close it in the viewport if it's the open one
    std::function<void(const std::filesystem::path&)> mOnWorldDeleted;

    void discover();

public:
    /// @brief Construct a WorldsPanel
    /// @param resourceManager Polled for getLoaded<IWorldAsset>() and loaded from
    /// @note resourceManager must outlive this panel
    explicit WorldsPanel(ResourceManager& resourceManager);

    /// @brief Set the callback fired when a row's Edit button is clicked
    /// @param callback Takes the world file's path
    void setOnWorldSelected(std::function<void(const std::filesystem::path&)> callback) {
        mOnWorldSelected = std::move(callback);
    }

    /// @brief Set the callback fired just before a world file is deleted
    /// @param callback Takes the world file's path
    void setOnWorldDeleted(std::function<void(const std::filesystem::path&)> callback) {
        mOnWorldDeleted = std::move(callback);
    }

    /// @brief Called once a project directory is open (see
    ///        ResourceBrowserPanel::openProjectDirectory(), which ChromeLayer also
    ///        forwards here)
    /// @param dir The now-open project directory
    void setProjectDirectory(const std::filesystem::path& dir);

    /// @brief Re-run discovery
    void refresh();

    /// @brief Draw the panel
    void draw();
};

} // namespace Aello::Edit
