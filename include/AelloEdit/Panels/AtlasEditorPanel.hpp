/**
 * @file AtlasEditorPanel.hpp
 * @author Shodan
 * @brief Modal window to build a new texture atlas - a grid overlaid on an
 *        imported texture, with named tile cells and named animation lines
 * @version 0.1
 * @date 2026-08-30
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include <Aello/Renderer/ITexture.hpp>
#include <Aello/Resource/ITextureAtlasAsset.hpp>
#include <Aello/Resource/Resource_fwd.hpp>

#include <vulkan/vulkan.h>

#include <array>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace Aello {

class IRenderer;
class IPipeline;
class ITexture;
class ITextureAsset;

} // namespace Aello

namespace Aello::Edit {

/// @brief Build texture atlases interactively: set grid size, name tiles and
///        animations, save the manifest.
/// @ingroup cpp_api
class AtlasEditorPanel {
private:
    ResourceManager* mResourceManager = nullptr; ///< Non-owning - set via setup()
    IRenderer* mRenderer = nullptr;              ///< Non-owning - set via setup()
    std::filesystem::path mProjectDir;

    std::shared_ptr<IPipeline> mPreviewPipeline; ///< Preview pipeline for texture rendering.

    std::shared_ptr<ITextureAsset> mTexture;   ///< The imported source texture, CPU-side
    std::unique_ptr<ITexture> mPreviewTexture; ///< GPU-resident, from mTexture->instantiate()
    VkDescriptorSet mPreviewTextureId = VK_NULL_HANDLE;

    std::string mImagePathForXml; ///< Written as <Image path="...">
    int mTileWidth = 16;
    int mTileHeight = 16;

    std::vector<AtlasManifestTile> mTiles;
    std::vector<AtlasManifestLine> mLines;

    enum class Mode { NameTile, DefineLine };
    Mode mMode = Mode::NameTile;

    bool mOpen = false;
    bool mOpenRequested = false;

    /// Cell awaiting tile name confirmation; pre-filled if already named.
    std::optional<std::pair<uint32_t, uint32_t>> mPendingTileCell; // (col, row)
    std::array<char, 128> mTileNameBuf{};
    bool mTileNamePopupRequested = false;

    /// Starting cell for two-click line definition (cleared when range confirmed).
    std::optional<std::pair<uint32_t, uint32_t>> mLineStartCell; // (col, row)
    std::optional<std::pair<uint32_t, uint32_t>>
        mPendingLineRange; // (startCol, row) - frameCount via mPendingLineCount
    uint32_t mPendingLineCount = 1;
    std::array<char, 128> mLineNameBuf{};
    float mLineFrameDuration = 0.1f;
    bool mLineLoop = true;
    bool mLineNamePopupRequested = false;

    std::array<char, 128> mSaveNameBuf{};

    /// @brief Set by openExisting() - the manifest path Save writes back to,
    ///        in place, instead of minting a new file from mSaveNameBuf. Empty
    ///        for a brand-new atlas from open().
    std::filesystem::path mEditPath;

    /// @brief Fired right after a successful Save, so ResourceBrowserPanel can
    ///        refresh() - see setOnSaved()
    std::function<void()> mOnSaved;

    void ensurePreviewPipeline();
    void rebuildPreviewTexture();

    /// @brief The grid-overlaid texture, click/hover handling, and the two
    ///        naming popups
    void drawCanvas();

    /// @brief Grid size fields, mode toggle, tile/line list, Save button
    void drawSidebar();

public:
    /// @param resourceManager Used to load the imported texture and, on Save,
    ///                        the freshly-written atlas - must outlive this panel
    /// @param renderer Used to build the one-off preview pipeline - must
    ///                 outlive this panel
    void setup(ResourceManager& resourceManager, IRenderer& renderer) {
        mResourceManager = &resourceManager;
        mRenderer = &renderer;
    }

    /// @brief Set the currently open project's directory
    void setProjectDirectory(const std::filesystem::path& dir) {
        mProjectDir = dir;
    }

    /// @brief Open the editor on a texture, discarding previous state.
    /// @param texturePath Absolute path to the texture file.
    void open(const std::filesystem::path& texturePath);

    /// @brief Reopen a saved atlas manifest for editing.
    /// @param atlasXmlPath Absolute path to the atlas manifest .xml file.
    /// @note A no-op (logs a warning) if the manifest is outside the
    ///       contiguous-grid shape or its source image cannot load.
    void openExisting(const std::filesystem::path& atlasXmlPath);

    /// @brief Set the callback fired right after a successful Save
    void setOnSaved(std::function<void()> callback) {
        mOnSaved = std::move(callback);
    }

    /// @brief Draw the modal if open. Call once per frame.
    void draw();
};

} // namespace Aello::Edit
