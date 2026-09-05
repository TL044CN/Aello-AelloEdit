/**
 * @file MaterialEditorPanel.hpp
 * @author Shodan
 * @brief Editor over a selected material's fields, embedded in ChromeLayer's
 *        unified left-side property panel
 * @version 0.4
 * @date 2026-08-30
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include "AelloEdit/Panels/ShaderPickerModal.hpp"

#include <Aello/Renderer/TextureBinding.hpp>
#include <Aello/Resource/IMaterialAsset.hpp>
#include <Aello/Resource/Resource_fwd.hpp>

#include <vulkan/vulkan.h>

#include <array>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace Aello {

class IRenderer;

} // namespace Aello

namespace Aello::GUI {

class AssetPreviewLayer;

} // namespace Aello::GUI

namespace Aello::Edit {

/// @brief Hand-written field editor for the currently selected IMaterialAsset
/// @ingroup cpp_api
class MaterialEditorPanel {
private:
    ResourceManager* mResourceManager = nullptr;            ///< Non-owning - set via setup()
    IRenderer* mRenderer = nullptr;                         ///< Non-owning - set via setup()
    Aello::GUI::AssetPreviewLayer* mPreviewLayer = nullptr; ///< Non-owning - set via setup()
    std::filesystem::path mProjectDir;

    std::shared_ptr<IMaterialAsset> mSelected;
    MaterialData mEditData;
    bool mDirty = false;

    /// @brief Set when an edit lands from an async modal callback (the texture
    ///        picker) rather than an inline widget - draw() pushes a fresh live
    ///        preview next frame. See draw()'s own live-preview block.
    bool mLivePreviewPending = false;

    std::array<char, 256> mVertexShaderBuf{};
    std::array<char, 256> mFragmentShaderBuf{};

    /// @brief The selected material's shaders' set=1 texture bindings, resolved on
    ///        select() - the rows the Textures section draws
    std::vector<std::pair<std::string, TextureShape>> mTextureSlots;

    /// @brief ImGui handle for mPreviewLayer's render target - the target is
    ///        created once and reused, so this is acquired once and never freed
    ///        (matches every other editor panel; ImGui_ImplVulkan_Shutdown
    ///        reclaims it)
    VkDescriptorSet mPreviewTextureId = VK_NULL_HANDLE;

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

    /// @brief Resolve mTextureSlots from the selected material's shaders' set=1
    ///        texture bindings - empty if the shaders can't be loaded yet
    void refreshTextureSlots();

    /// @brief Queue the offscreen lit preview to (re)instantiate the selected
    ///        material - safe to call from drawContent(), applied next frame
    void requestPreview();

    /// @brief Draw the "Textures" section - one row per shader texture binding
    /// @return true if any binding was reassigned/cleared this frame
    bool drawTextureSection();

    /// @brief Draw the live offscreen preview image + its cube/sphere toggle
    void drawPreview();

public:
    /// @param resourceManager Resolves the material's shaders/textures - must
    ///                        outlive this panel
    /// @param renderer Instantiates the preview material - must outlive this panel
    /// @param previewLayer The shared offscreen preview layer this panel drives -
    ///                     must outlive this panel
    void setup(ResourceManager& resourceManager, IRenderer& renderer, Aello::GUI::AssetPreviewLayer& previewLayer) {
        mResourceManager = &resourceManager;
        mRenderer = &renderer;
        mPreviewLayer = &previewLayer;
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
    ///        current data and (re)queues the preview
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
