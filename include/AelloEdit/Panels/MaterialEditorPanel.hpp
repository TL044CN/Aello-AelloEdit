/**
 * @file MaterialEditorPanel.hpp
 * @author Shodan
 * @brief Editor over a selected material's fields, embedded in ChromeLayer's
 *        unified left-side property panel
 * @version 0.2
 * @date 2026-08-29
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include "AelloEdit/Panels/ShaderPickerModal.hpp"
#include "AelloEdit/PreviewIcons.hpp"

#include <Aello_GUI/Debug/DebugPreviewAtlas.hpp>

#include <Aello/Renderer/UVRect.hpp>
#include <Aello/Resource/IMaterialAsset.hpp>
#include <Aello/Resource/Resource_fwd.hpp>

#include <vulkan/vulkan.h>

#include <array>
#include <filesystem>
#include <functional>
#include <memory>

namespace Aello {

class IRenderer;

} // namespace Aello

namespace Aello::Edit {

/// @brief Hand-written field editor for the currently selected IMaterialAsset
class MaterialEditorPanel {
private:
    static constexpr uint32_t cePreviewSizePx = 96;

    ResourceManager* mResourceManager = nullptr; ///< Non-owning - set via setup()
    IRenderer* mRenderer = nullptr;              ///< Non-owning - set via setup()
    std::filesystem::path mProjectDir;

    std::shared_ptr<IMaterialAsset> mSelected;
    MaterialData mEditData;
    bool mDirty = false;

    std::array<char, 256> mVertexShaderBuf{};
    std::array<char, 256> mFragmentShaderBuf{};

    Aello::GUI::DebugPreviewAtlasHandle mPreviewAtlas;
    VkDescriptorSet mPreviewTextureId = VK_NULL_HANDLE;
    UVRect mPreviewUv;

    /// @brief Fired when a shader field's picker resolves to a chosen/created
    ///        shader - see setOnShaderChosen()
    std::function<void(const std::filesystem::path&)> mOnShaderChosen;

    /// @brief Fired when a shader field's Edit button is clicked - see
    ///        setOnEditCurrentShaderRequested()
    std::function<void(const std::filesystem::path&)> mOnEditCurrentShaderRequested;

    /// @brief Fired right after a successful Save, with the saved material's
    ///        path - see setOnSaved()
    std::function<void(std::filesystem::path)> mOnSaved;

    /// @brief Open ShaderPickerModal for `stage`, writing whatever it resolves
    ///        to into `buffer` (as a "shaders/<file>" project-relative string,
    ///        matching MaterialData's own path convention) and firing
    ///        mOnShaderChosen with the picker's own (absolute) result
    void requestShaderPick(std::array<char, 256>& buffer, ShaderPickerModal::Stage stage);

    /// @brief Re-bake mPreviewAtlas/mPreviewTextureId from mEditData.albedo -
    ///        call once on select(), then again only when Albedo actually edits
    void rebakePreview();

public:
    /// @param resourceManager Used to build the preview's own texture asset
    /// @note This must outlive the panel
    /// @param renderer Used to build the preview's own thumbnail atlas - must
    ///                 outlive this panel
    void setup(ResourceManager& resourceManager, IRenderer& renderer) {
        mResourceManager = &resourceManager;
        mRenderer = &renderer;
    }

    /// @brief Set the currently open project's directory
    void setProjectDirectory(const std::filesystem::path& dir) {
        mProjectDir = dir;
    }

    /// @brief Get whether a material is currently selected
    bool hasSelection() const {
        return mSelected != nullptr;
    }

    /// @brief Select `material` for editing - takes a fresh working copy of its
    ///        current data and re-bakes the preview immediately
    /// @param material A loaded material asset
    void select(std::shared_ptr<IMaterialAsset> material);

    /// @brief Set the callback fired when a shader field's picker resolves to a
    ///        chosen/created shader
    /// @param callback Takes the resolved shader's compiled .spv path
    void setOnShaderChosen(std::function<void(const std::filesystem::path&)> callback) {
        mOnShaderChosen = std::move(callback);
    }

    /// @brief Set the callback fired when a shader field's Edit button is
    ///        clicked
    /// @param callback Takes the field's currently-assigned .spv path
    void setOnEditCurrentShaderRequested(std::function<void(const std::filesystem::path&)> callback) {
        mOnEditCurrentShaderRequested = std::move(callback);
    }

    /// @brief Set the callback fired right after a successful Save
    /// @param callback Called with the saved material's path
    void setOnSaved(std::function<void(std::filesystem::path)> callback) {
        mOnSaved = std::move(callback);
    }

    /// @brief Draw this panel's content into the currently-open ImGui window
    void drawContent();
};

} // namespace Aello::Edit
