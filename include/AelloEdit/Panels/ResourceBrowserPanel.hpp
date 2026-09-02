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

/// @brief Lets AelloEdit open an arbitrary project directory and see what's in it
class ResourceBrowserPanel {
private:
    static constexpr float ceIconSize = 44.0f;
    static constexpr float ceCellSize = 64.0f;

    /// @brief One row, loaded or not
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
    std::vector<Row> mTextureRows; ///< Plain image textures only (atlases -> mAtlasRows)
    std::vector<Row> mAtlasRows;   ///< Atlas manifests, their own tab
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

    /// @brief Fired when "+ New Atlas" (after picking+importing a texture) or
    ///        a Texture row's "New Atlas from this Texture" context menu item
    ///        is clicked - see setOnNewAtlasRequested()
    std::function<void(std::filesystem::path)> mOnNewAtlasRequested;

    /// @brief Fired when an Atlas row's "Edit" is clicked - see
    ///        setOnEditAtlasRequested()
    std::function<void(std::filesystem::path)> mOnEditAtlasRequested;

    /// @brief Draw the "+ New Atlas" button - imports a texture (same
    ///        picker+copy-into-project flow as drawImportButton()) then fires
    ///        mOnNewAtlasRequested with the imported copy's own path
    void drawNewAtlasButton();

    /// @brief Draw the "New Material" button + its name-entry popup, and create the
    ///        file/load it on confirm
    void drawNewMaterialModal();

    /// @brief Draw the "+ Import .mtl" button - picks a Wavefront .mtl, converts
    ///        its first material into an Aello <Material> XML in this project's
    ///        materials/ dir (copying any referenced textures into textures/),
    ///        and loads it
    void drawImportMtlButton();

    /// @brief Draw the "+ New Entity" button - prompts for a name (via
    ///        FileDialog::requestPromptText) and creates a blank prefab (a
    ///        Transform, nothing else) via IEntityAsset::writeNewFile()
    void drawNewEntityButton();

    /// @brief Draw a "+ Add ..." button that imports an existing file from
    ///        anywhere on disk into this project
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

    /// @brief The actual "+ Add ..." logic once a file's been picked
    void importFile(const std::string& dialogTitle, const std::vector<std::string>& filterPatterns,
                    const std::string& subdirName, const std::function<void(const std::filesystem::path&)>& load);

    /// @brief Rebuild every row and pack a fresh shared atlas from whatever's
    ///        currently loaded, plus a directory walk for what isn't
    void rebuildRows();

    /// @brief (Re-)register friendly `<kind>.<stem>` catalog ids for every
    ///        conventional project subdir (see ProjectLayout). Idempotent - call
    ///        after any create/import/rename/delete so new ids resolve without a
    ///        restart.
    void registerAssetIds();

    /// @brief A row's caption: the file's registered asset ID if it has one,
    ///        otherwise its project-relative path (full path shown on hover)
    std::string captionFor(const std::filesystem::path& file) const;

    void drawTab(const char* title, std::vector<Row>& rows,
                 const std::function<void(const std::filesystem::path&)>& load,
                 const std::function<void()>& extraHeader = nullptr);
    /// @return True if this row's underlying data changed this frame (a Load
    ///          click, or a context-menu Duplicate/Delete)
    bool drawRow(Row& row, int& column, int columns, const std::function<void(const std::filesystem::path&)>& load);

public:
    /// @brief Construct a ResourceBrowserPanel
    /// @param resourceManager Scanned/loaded from, and polled for getLoaded<T>()
    /// @param renderer Used to build the shared thumbnail atlas
    /// @note resourceManager and renderer must outlive this panel
    ResourceBrowserPanel(ResourceManager& resourceManager, IRenderer& renderer);

    /// @brief Open a project directory: scanDirectory()s it (path->ID registration,
    ///        does not load anything), enables ResourceManager hot-reload, and refresh()es
    /// @param dir The project directory to open
    void openProjectDirectory(const std::filesystem::path& dir);

    /// @brief Get the currently open project directory, or an empty path if none
    const std::filesystem::path& getProjectDirectory() const {
        return mProjectDir;
    }

    /// @brief Rebuild every row from current state
    void refresh();

    /// @brief Set the callback fired when a loaded Material row is clicked
    /// @param callback Takes the clicked row's own loaded IMaterialAsset
    void setOnMaterialSelected(std::function<void(std::shared_ptr<IMaterialAsset>)> callback) {
        mOnMaterialSelected = std::move(callback);
    }

    /// @brief Set the callback fired when a Shader row is clicked
    /// @param callback Takes the clicked row's own shader source path
    void setOnShaderSelected(std::function<void(std::filesystem::path)> callback) {
        mOnShaderSelected = std::move(callback);
    }

    /// @brief Set the callback fired when an Entity row's "Place in Scene"
    ///        context menu item is clicked
    /// @param callback Takes the clicked row's own .entity.xml path
    void setOnPlaceEntityRequested(std::function<void(std::filesystem::path)> callback) {
        mOnPlaceEntityRequested = std::move(callback);
    }

    /// @brief Set the callback fired when "+ New Atlas" or a Texture row's
    ///        "New Atlas from this Texture" context menu item is clicked
    /// @param callback Takes the source texture's own path
    void setOnNewAtlasRequested(std::function<void(std::filesystem::path)> callback) {
        mOnNewAtlasRequested = std::move(callback);
    }

    /// @brief Set the callback fired when an Atlas row's "Edit" is clicked
    /// @param callback Takes the atlas manifest's own .xml path
    void setOnEditAtlasRequested(std::function<void(std::filesystem::path)> callback) {
        mOnEditAtlasRequested = std::move(callback);
    }

    /// @brief Call from ChromeLayer::onAssetReloaded() (Application dispatches
    ///        AssetReloadedEvent to every layer that way, not via a raw ResourceManager
    ///        event callback
    /// @note This is a convenience method to avoid having to manually call refresh()
    ///       after each asset reload.
    void onAssetReloaded() {
        refresh();
    }

    /// @brief Draw the panel
    void draw();
};

} // namespace Aello::Edit
