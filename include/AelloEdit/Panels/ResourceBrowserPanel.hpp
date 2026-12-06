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

/// @brief Project resource browser.
/// @ingroup cpp_api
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
    VkDescriptorSet mAtlasTextureId = VK_NULL_HANDLE; ///< Thumbnail atlas texture handle.

    std::vector<Row> mMaterialRows;
    std::vector<Row> mTextureRows; ///< Plain image textures only (atlases -> mAtlasRows)
    std::vector<Row> mAtlasRows;   ///< Atlas manifests, their own tab
    std::vector<Row> mMeshRows;
    std::vector<Row> mEntityRows;
    std::vector<Row> mFontRows;
    std::vector<Row> mSoundRows;
    std::vector<Row> mShaderRows;
    std::vector<Row> mScriptRows; ///< scripts/*.cs + *.csproj (skipping bin/ and obj/)
    std::vector<Row> mParticleRows;

    bool mShowDefaults = false; ///< Include generated default assets.

    std::array<char, 256> mNewMaterialNameInput{};
    bool mNewMaterialModalRequested = false;

    std::array<char, 256> mNewEmitterNameInput{};
    std::filesystem::path mNewEmitterTexture;
    bool mNewEmitterModalRequested = false;

    /// Fired when an emitter is added to the scene.
    std::function<void(std::filesystem::path)> mOnPlaceEmitterRequested;

    /// Fired when a Material row is clicked.
    std::function<void(std::shared_ptr<IMaterialAsset>)> mOnMaterialSelected;

    /// Fired when a Shader row is clicked.
    std::function<void(std::filesystem::path)> mOnShaderSelected;

    /// Fired when a Script row is clicked.
    std::function<void(std::filesystem::path)> mOnScriptSelected;

    /// Fired when "+ New Script" is confirmed.
    std::function<void(std::string)> mOnNewScriptRequested;

    /// Fired when an Entity row's "Place in Scene" is clicked.
    std::function<void(std::filesystem::path)> mOnPlaceEntityRequested;

    /// Fired when "+ New Atlas" or "New Atlas from this Texture" is clicked.
    std::function<void(std::filesystem::path)> mOnNewAtlasRequested;

    /// Fired when an Atlas row's "Edit" is clicked.
    std::function<void(std::filesystem::path)> mOnEditAtlasRequested;

    /// Fired after "+ Import Model" finishes.
    std::function<void(std::string)> mOnModelImported;

    /// @brief Draw the "+ New Atlas" button.
    void drawNewAtlasButton();

    /// @brief Draw the "New Material" button and name-entry modal.
    void drawNewMaterialModal();

    /// @brief Draw the "+ New Emitter" button and its modal.
    void drawNewEmitterModal();

    /// @brief Draw the "+ Import .mtl" button.
    void drawImportMtlButton();

    /// @brief Draw the "+ Import Model" button.
    void drawImportModelButton();

    /// @brief Draw the "+ New Entity" button.
    void drawNewEntityButton();

    /// @brief Draw an import button for a file type.
    /// @param label Button label, e.g. "+ Add Texture".
    /// @param dialogTitle File picker window title.
    /// @param filterPatterns Glob patterns (e.g. "*.png").
    /// @param subdirName Project subdirectory to copy into.
    /// @param load Called with the imported file's new path.
    void drawImportButton(const char* label, const std::string& dialogTitle,
                          const std::vector<std::string>& filterPatterns, const std::string& subdirName,
                          const std::function<void(const std::filesystem::path&)>& load);

    /// @brief Execute the import logic once a file is picked.
    void importFile(const std::string& dialogTitle, const std::vector<std::string>& filterPatterns,
                    const std::string& subdirName, const std::function<void(const std::filesystem::path&)>& load);

    /// @brief Rebuild every row and pack a fresh thumbnail atlas.
    void rebuildRows();

    /// @brief Register friendly asset IDs for project subdirectories.
    void registerAssetIds();

    /// @brief Get a row's caption: its registered asset ID.
    /// @param file The row's underlying file.
    std::string captionFor(const std::filesystem::path& file) const;

    /// @brief Check if a file is an editor-generated default.
    /// @param file The candidate file.
    bool isEditorDefault(const std::filesystem::path& file) const;

    void drawTab(const char* title, std::vector<Row>& rows,
                 const std::function<void(const std::filesystem::path&)>& load,
                 const std::function<void()>& extraHeader = nullptr);
    /// @brief Draw a single row.
    /// @return True if the row's data changed this frame.
    bool drawRow(Row& row, int& column, int columns, const std::function<void(const std::filesystem::path&)>& load);

public:
    /// @param resourceManager Used to query and load assets.
    /// @param renderer Used to build the thumbnail atlas.
    /// @note Both must outlive this panel.
    ResourceBrowserPanel(ResourceManager& resourceManager, IRenderer& renderer);

    /// @brief Open a project directory.
    /// @param dir The project directory to open.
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

    /// @brief Set the callback fired when a Script row is clicked
    /// @param callback Takes the clicked row's own .cs or .csproj path
    void setOnScriptSelected(std::function<void(std::filesystem::path)>&& callback) {
        mOnScriptSelected = std::move(callback);
    }

    /// @brief Set the callback fired when "+ New Script" is confirmed, which
    ///        also enables the "+ New Script" button
    /// @param callback Takes the entered C# class name; owns creating the file
    ///                 and refreshing the browser
    void setOnNewScriptRequested(std::function<void(std::string)>&& callback) {
        mOnNewScriptRequested = std::move(callback);
    }

    /// @brief Show or hide the editor's own generated default assets
    /// @param show True to list them alongside project assets
    void setShowDefaults(bool show) {
        if (show == mShowDefaults) return;
        mShowDefaults = show;
        refresh();
    }

    /// @brief Set the callback fired when an Entity row's "Place in Scene"
    ///        context menu item is clicked
    /// @param callback Takes the clicked row's own .entity.xml path
    void setOnPlaceEntityRequested(std::function<void(std::filesystem::path)> callback) {
        mOnPlaceEntityRequested = std::move(callback);
    }

    /// @brief Set the callback fired when a loaded emitter row asks for a scene entity
    /// @param callback Takes the path of the emitter .xml
    void setOnPlaceEmitterRequested(std::function<void(std::filesystem::path)> callback) {
        mOnPlaceEmitterRequested = std::move(callback);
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

    /// @brief Set the callback fired after "+ Import Model" completes
    /// @param callback Takes the imported `.mesh.xml`'s `$`-id
    void setOnModelImported(std::function<void(std::string)> callback) {
        mOnModelImported = std::move(callback);
    }

    /// @brief Refresh on asset reload.
    void onAssetReloaded() {
        refresh();
    }

    /// @brief Draw the panel
    void draw();
};

} // namespace Aello::Edit
