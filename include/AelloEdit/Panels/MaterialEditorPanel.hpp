/**
 * @file MaterialEditorPanel.hpp
 * @author Shodan
 * @brief Editor for the selected material's properties.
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

    /// Queues a live preview update from async callbacks.
    bool mLivePreviewPending = false;

    std::array<char, 256> mVertexShaderBuf{};
    std::array<char, 256> mFragmentShaderBuf{};

    /// Texture bindings from the material's shaders.
    std::vector<std::pair<std::string, TextureShape>> mTextureSlots;

    /// ImGui handle for the preview render target.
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

    /// @brief Open ShaderPickerModal and fire mOnShaderChosen on resolution.
    /// @param buffer Receives the shader's project-relative path.
    /// @param stage Shader stage to pick.
    void requestShaderPick(std::array<char, 256>& buffer, ShaderPickerModal::Stage stage);

    /// @brief Update texture bindings from the material's shaders.
    void refreshTextureSlots();

    /// @brief Queue the preview to instantiate the selected material.
    void requestPreview();

    /// @brief Draw the "Textures" section - one row per shader texture binding
    /// @return true if any binding was reassigned/cleared this frame
    bool drawTextureSection();

    /// @brief Draw the preview image.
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

    bool hasSelection() const {
        return mSelected != nullptr;
    }

    /// @brief Select a material for editing.
    /// @param material A loaded material asset.
    void select(std::shared_ptr<IMaterialAsset> material);

    /// @brief Set the callback fired when a shader is chosen.
    /// @param callback Receives the resolved shader's compiled .spv path.
    void setOnShaderChosen(std::function<void(const std::filesystem::path&)> callback) {
        mOnShaderChosen = std::move(callback);
    }

    /// @brief Set the callback fired when a shader's Edit button is clicked.
    /// @param callback Receives the field's currently-assigned .spv path.
    void setOnEditCurrentShaderRequested(std::function<void(const std::filesystem::path&)> callback) {
        mOnEditCurrentShaderRequested = std::move(callback);
    }

    /// @brief Set the callback fired after saving.
    /// @param callback Receives the saved material's path.
    void setOnSaved(std::function<void(std::filesystem::path)> callback) {
        mOnSaved = std::move(callback);
    }

    /// @brief Draw the panel's content into the open ImGui window.
    void drawContent();
};

} // namespace Aello::Edit
