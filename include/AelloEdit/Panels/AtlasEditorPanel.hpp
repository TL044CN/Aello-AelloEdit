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

/// @brief Lets the user build a brand-new Aello texture atlas interactively:
///        import a texture, specify a grid cell size in pixels, click a cell
///        to name it, or select a contiguous run of cells on one row to name
///        as a timed animation Line - then save it as a real, schema-valid
///        atlas manifest via ITextureAtlasAsset::writeNewFile().
/// @details open() starts a new atlas from a blank grid; openExisting() reopens
///          a previously-saved manifest for further edits, as long as it's
///          within the single-image contiguous-grid shape
///          ITextureAtlasAsset::readManifestSpec() can round-trip.
///          Modeled as its own large ImGui::BeginPopupModal rather than a
///          shared-Inspector-column panel like MaterialEditorPanel - a
///          grid-overlay editor needs real canvas space
///          those narrow columns don't have, the same reasoning
///          NativeFileDialog's own directory browser already follows.
/// @ingroup cpp_api
class AtlasEditorPanel {
private:
    ResourceManager* mResourceManager = nullptr; ///< Non-owning - set via setup()
    IRenderer* mRenderer = nullptr;              ///< Non-owning - set via setup()
    std::filesystem::path mProjectDir;

    /// @brief Built lazily on first open() - exists purely as a vehicle for
    ///        ITextureAsset::instantiate()'s texture upload (a real ITexture,
    ///        with a GPU sampler/imageView, only ever comes from a pipeline-
    ///        bound instantiate() call - see ITextureAsset.hpp's own doc
    ///        comment). Never actually bound/drawn with - reuses AelloGUI's
    ///        own already-compiled "aello_gui_world_quad" shader pair (its
    ///        fragment shader's "diffuseTexture" binding is all this needs),
    ///        so no new shader files/CMake wiring are needed for this.
    std::shared_ptr<IPipeline> mPreviewPipeline;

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

    /// @brief The cell a "Name Tile" click just targeted, awaiting confirmation
    ///        in the name popup - pre-filled if that cell was already named
    std::optional<std::pair<uint32_t, uint32_t>> mPendingTileCell; // (col, row)
    std::array<char, 128> mTileNameBuf{};
    bool mTileNamePopupRequested = false;

    /// @brief "Define Line" is a two-click flow: the first click on a row sets
    ///        this anchor; the second click (same row) computes the run and
    ///        opens the line-naming popup, clearing this back to nullopt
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

    /// @brief Open the editor on `texturePath`, discarding any previous
    ///        working state (tiles/lines/grid size) - see this class's own
    ///        doc comment on why this never resumes an existing atlas
    /// @param texturePath An already-imported (or freshly-imported) texture's
    ///                    own absolute path
    void open(const std::filesystem::path& texturePath);

    /// @brief Reopen an already-saved atlas manifest for editing - populates the
    ///        grid size, tiles and lines from it, and Save writes back to the
    ///        same file
    /// @param atlasXmlPath The atlas manifest .xml to reopen
    /// @note A no-op (logs a warning) if the manifest is outside the shape
    ///       ITextureAtlasAsset::readManifestSpec() can represent, or its source
    ///       image can't be loaded
    void openExisting(const std::filesystem::path& atlasXmlPath);

    /// @brief Set the callback fired right after a successful Save
    void setOnSaved(std::function<void()> callback) {
        mOnSaved = std::move(callback);
    }

    /// @brief Draw the modal if open() has been called and Save/Cancel hasn't
    ///        closed it yet - a no-op otherwise. Call once per frame.
    void draw();
};

} // namespace Aello::Edit
