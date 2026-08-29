/**
 * @file ResourceBrowserPanel.hpp
 * @author Shodan
 * @brief Panel to open a project directory and browse its materials, textures,
 *        meshes, entities, fonts, sounds, and shaders
 * @version 0.2
 * @date 2026-08-29
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include "AelloEdit/PreviewIcons.hpp"

#include <Aello_GUI/Debug/DebugPreviewAtlas.hpp>

#include <Aello/Renderer/UVRect.hpp>
#include <Aello/Resource/Resource_fwd.hpp>

#include <vulkan/vulkan.h>

#include <array>
#include <filesystem>
#include <functional>
#include <glm/glm.hpp>
#include <memory>
#include <string>
#include <vector>

namespace Aello {

class IRenderer;

} // namespace Aello

namespace Aello::Edit {

/// @brief Lets AelloEdit open an arbitrary project directory and see what's in it -
///        the foundation every other panel's own asset pickers build on
/// @details One tab per kind (Materials, Textures - atlases included, Meshes,
///          Entities, Fonts, Sounds, Shaders; worlds live in WorldsPanel instead,
///          not here - see ChromeLayer, which docks it alongside ScenePanel).
///          Every row shows an icon with its name underneath: an unloaded row
///          always shows a generic per-kind icon (see PreviewIcons.hpp); a
///          loaded row shows real content where there's something meaningful to
///          show (a texture as a textured quad, a material as a CPU-baked lit
///          sphere tinted by its own albedo, a font as its own real "Aa" glyphs) or
///          still a generic icon where there isn't (meshes, sounds, shaders).
///          Unlike Aello_GUI::MaterialDebugWindow (a fixed snapshot taken once at
///          construction), this panel rebuilds its rows on refresh() - loading a
///          new asset is a core editor workflow, not a one-off debug snapshot.
///          Once a project is open, hot-reload is enabled on the ResourceManager -
///          Aello::Application::run() already polls checkForChanges() every frame
///          and dispatches AssetReloadedEvent to every layer's onAssetReloaded()
///          (see ChromeLayer's own override, which calls onAssetReloaded() below),
///          so an already-loaded asset edited on disk (externally, outside
///          AelloEdit) refreshes its row/thumbnail on its own, without a manual
///          Refresh click. Every row's icon also responds to hover (a highlight
///          outline + a tooltip showing its full path) and right-click (a
///          Duplicate/Delete context menu - Delete only enabled for a not-yet-
///          loaded row, since nothing in ResourceManager can unload an asset
///          that's already loaded, a real engine gap, not an oversight here).
class ResourceBrowserPanel {
private:
    static constexpr float ceIconSize = 44.0f;
    static constexpr float ceCellSize = 64.0f;

    /// @brief One row, loaded or not - hasThumbnail picks real packed content
    ///        (uv/atlas) vs. a generic per-kind icon (see PreviewIcons.hpp).
    ///        path is always the row's real file path, loaded or not - used for
    ///        the Load button when unloaded, and for click-to-edit/Duplicate/
    ///        Delete regardless of loaded state.
    struct Row {
        std::string caption;
        IconKind kind = IconKind::Material;
        bool loaded = false;
        bool hasThumbnail = false; ///< Only meaningful when loaded
        UVRect uv;
        std::filesystem::path path;
    };

    ResourceManager& mResourceManager;
    IRenderer& mRenderer;

    std::filesystem::path mProjectDir;

    Aello::GUI::DebugPreviewAtlasHandle mAtlasHandle;
    VkDescriptorSet mAtlasTextureId = VK_NULL_HANDLE; ///< Registered/re-registered lazily, see draw()

    std::vector<Row> mMaterialRows;
    std::vector<Row> mTextureRows; ///< Textures and atlases together
    std::vector<Row> mMeshRows;
    std::vector<Row> mEntityRows;
    std::vector<Row> mFontRows;
    std::vector<Row> mSoundRows;
    std::vector<Row> mShaderRows;

    std::array<char, 256> mNewMaterialNameInput{};
    bool mNewMaterialModalRequested = false;

    /// @brief Fired when a loaded Material row is clicked - see setOnMaterialSelected()
    std::function<void(std::shared_ptr<IMaterialAsset>)> mOnMaterialSelected;

    /// @brief Fired when a Shader row is clicked - see setOnShaderSelected()
    std::function<void(std::filesystem::path)> mOnShaderSelected;

    /// @brief Fired when an Entity row's "Place in Scene" context menu item is
    ///        clicked - see setOnPlaceEntityRequested()
    std::function<void(std::filesystem::path)> mOnPlaceEntityRequested;

    /// @brief Draw the "New Material" button + its name-entry popup, and create the
    ///        file/load it on confirm - see IMaterialAsset::writeNewFile(). Also
    ///        generates+compiles a fresh starter vertex/fragment shader pair for
    ///        the new material (see ShaderTemplates.hpp) rather than referencing
    ///        shader paths that may not exist yet in a brand-new project.
    void drawNewMaterialModal();

    /// @brief Draw the "+ New Entity" button - prompts for a name (via
    ///        FileDialog::requestPromptText) and creates a blank prefab (a
    ///        Transform, nothing else) via IEntityAsset::writeNewFile() - distinct
    ///        from ScenePanel's own "New Entity" (which adds a live entity to
    ///        the currently open World, not a standalone reusable prefab file)
    void drawNewEntityButton();

    /// @brief Draw a "+ Add ..." button that imports an existing file from
    ///        anywhere on disk into this project - see importFile()
    /// @param label The button's own label, e.g. "+ Add Texture"
    /// @param dialogTitle The native file picker's window title
    /// @param filterPatterns Glob patterns (e.g. "*.png") the picker restricts to
    /// @param subdirName Which of this project's conventional subdirectories
    ///                    (see ChromeLayer::createProjectScaffold()) to copy into
    /// @param load Called with the copied file's new project-relative path once
    ///             imported, to actually load it (e.g. ResourceManager::load<T>)
    void drawImportButton(const char* label, const std::string& dialogTitle,
                          const std::vector<std::string>& filterPatterns, const std::string& subdirName,
                          const std::function<void(const std::filesystem::path&)>& load);

    /// @brief The actual "+ Add ..." logic once a file's been picked - see
    ///        drawImportButton()
    void importFile(const std::string& dialogTitle, const std::vector<std::string>& filterPatterns,
                    const std::string& subdirName, const std::function<void(const std::filesystem::path&)>& load);

    /// @brief Rebuild every row and pack a fresh shared atlas from whatever's
    ///        currently loaded, plus a directory walk for what isn't
    void rebuildRows();

    void drawTab(const char* title, std::vector<Row>& rows,
                 const std::function<void(const std::filesystem::path&)>& load,
                 const std::function<void()>& extraHeader = nullptr);
    /// @return True if this row's underlying data changed this frame (a Load
    ///          click, or a context-menu Duplicate/Delete) - the caller's row
    ///          vector was just rebuilt out from under it, see drawTab()
    bool drawRow(Row& row, int& column, int columns, const std::function<void(const std::filesystem::path&)>& load);

public:
    /// @param resourceManager Scanned/loaded from, and polled for getLoaded<T>() - must
    ///                        outlive this panel
    /// @param renderer Used to build the shared thumbnail atlas - must outlive this panel
    ResourceBrowserPanel(ResourceManager& resourceManager, IRenderer& renderer);

    /// @brief Open a project directory: scanDirectory()s it (path->ID registration,
    ///        does not load anything), enables ResourceManager hot-reload, and refresh()es
    /// @param dir The project directory to open
    void openProjectDirectory(const std::filesystem::path& dir);

    /// @brief Get the currently open project directory, or an empty path if none
    const std::filesystem::path& getProjectDirectory() const {
        return mProjectDir;
    }

    /// @brief Rebuild every row from current state - call after openProjectDirectory(),
    ///        after loading an asset from an Unloaded row, or whenever the displayed
    ///        list should reflect a change
    void refresh();

    /// @brief Set the callback fired when a loaded Material row is clicked -
    ///        wired by ChromeLayer to MaterialEditorPanel::select()
    /// @param callback Takes the clicked row's own loaded IMaterialAsset
    void setOnMaterialSelected(std::function<void(std::shared_ptr<IMaterialAsset>)> callback) {
        mOnMaterialSelected = std::move(callback);
    }

    /// @brief Set the callback fired when a Shader row is clicked - wired by
    ///        ChromeLayer to ShaderEditorPanel::openShaderSource()
    /// @param callback Takes the clicked row's own shader source path
    void setOnShaderSelected(std::function<void(std::filesystem::path)> callback) {
        mOnShaderSelected = std::move(callback);
    }

    /// @brief Set the callback fired when an Entity row's "Place in Scene"
    ///        context menu item is clicked - wired by ChromeLayer to
    ///        SceneViewportLayer::placePrefab()
    /// @param callback Takes the clicked row's own .entity.xml path
    void setOnPlaceEntityRequested(std::function<void(std::filesystem::path)> callback) {
        mOnPlaceEntityRequested = std::move(callback);
    }

    /// @brief Call from ChromeLayer::onAssetReloaded() (Application dispatches
    ///        AssetReloadedEvent to every layer that way, not via a raw ResourceManager
    ///        event callback - see this class's own doc comment) - just refresh()es
    void onAssetReloaded() {
        refresh();
    }

    /// @brief Draw the panel - call once per frame from an ImGui-drawing layer's
    ///        onRender(), before ImGuiLayer's own (see ImGuiLayer's doc comment on
    ///        frame ordering)
    void draw();
};

} // namespace Aello::Edit
