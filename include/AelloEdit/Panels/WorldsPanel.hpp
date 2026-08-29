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
///        into its own dockable window - by default docked as a sibling tab to
///        ScenePanel (see ChromeLayer's buildDefaultDockLayout()), since picking
///        which world to open is a natural companion to the entity hierarchy of
///        whichever one is currently open, not a resource to preview inline the way
///        a material or texture is. Every row - loaded or not - shows the same
///        generic World icon (see PreviewIcons.hpp): unlike materials/textures, a
///        world file has no single-image visual to show.
class WorldsPanel {
private:
    struct Row {
        std::string caption;
        std::filesystem::path path; ///< Always set, even for an already-loaded row - see Edit button
    };

    ResourceManager& mResourceManager;
    std::filesystem::path mProjectDir;

    std::vector<Row> mLoadedRows;
    std::vector<Row> mUnloadedRows;

    /// @brief Called when a row's Edit button is clicked (after Load, for a
    ///        previously-unloaded row) - see setOnWorldSelected()
    std::function<void(const std::filesystem::path&)> mOnWorldSelected;

    void discover();

public:
    /// @param resourceManager Polled for getLoaded<IWorldAsset>() and loaded from - must
    ///                        outlive this panel
    explicit WorldsPanel(ResourceManager& resourceManager);

    /// @brief Set the callback fired when a row's Edit button is clicked - wired
    ///        by ChromeLayer to SceneViewportLayer::openWorld()
    /// @param callback Takes the world file's path
    void setOnWorldSelected(std::function<void(const std::filesystem::path&)> callback) {
        mOnWorldSelected = std::move(callback);
    }

    /// @brief Called once a project directory is open (see
    ///        ResourceBrowserPanel::openProjectDirectory(), which ChromeLayer also
    ///        forwards here) - (re)discovers this project's world files
    /// @param dir The now-open project directory
    void setProjectDirectory(const std::filesystem::path& dir);

    /// @brief Re-run discovery - call after loading a world from an Unloaded row, or
    ///        whenever the displayed list should reflect a change
    void refresh();

    /// @brief Draw the panel - call once per frame from an ImGui-drawing layer's
    ///        onRender(), before ImGuiLayer's own
    void draw();
};

} // namespace Aello::Edit
