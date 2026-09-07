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

/// @brief Browser for the project's world files.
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

    /// Called when a row's Edit button is clicked.
    std::function<void(const std::filesystem::path&)> mOnWorldSelected;

    /// Called before a world file is deleted.
    std::function<void(const std::filesystem::path&)> mOnWorldDeleted;

    void discover();

public:
    /// @param resourceManager Used to query and load worlds.
    /// @note Must outlive this panel.
    explicit WorldsPanel(ResourceManager& resourceManager);

    /// @brief Set the world-selected callback.
    /// @param callback Receives the world file path.
    void setOnWorldSelected(std::function<void(const std::filesystem::path&)> callback) {
        mOnWorldSelected = std::move(callback);
    }

    /// @brief Set the world-deleted callback.
    /// @param callback Receives the world file path.
    void setOnWorldDeleted(std::function<void(const std::filesystem::path&)> callback) {
        mOnWorldDeleted = std::move(callback);
    }

    /// @brief Set the current project directory.
    /// @param dir The project directory.
    void setProjectDirectory(const std::filesystem::path& dir);

    /// @brief Refresh world discovery.
    void refresh();

    /// @brief Draw the panel
    void draw();
};

} // namespace Aello::Edit
