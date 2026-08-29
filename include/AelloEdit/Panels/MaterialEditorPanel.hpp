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

/// @brief Hand-written field editor for the currently selected IMaterialAsset -
///        not reflection-driven like InspectorPanel, since MaterialData isn't an
///        ECS component (no Aello::ComponentTraits exists for it). Selected via
///        ResourceBrowserPanel's onMaterialSelected callback (see ChromeLayer's
///        wiring), which passes a loaded material's own shared_ptr.
/// @details Has no ImGui::Begin()/End() of its own - drawContent() draws
///          directly into whatever window is already open (ChromeLayer's
///          shared "Inspector" window - see its own doc comment on why this
///          isn't a separate permanently-docked tab). Edits accumulate into a
///          working `MaterialData` copy, applied to disk (and adopted as the
///          asset's live snapshot) only on Save via IMaterialAsset::save() -
///          nothing here writes through immediately. Each shader field is a
///          "Select..." button opening ShaderPickerModal (list existing
///          shaders under the project's shaders/ dir, or create a new one from
///          a starter template) rather than a raw path text box - picking or
///          creating one always leaves a freshly-compiled .spv behind (see
///          ShaderPickerModal's own doc comment), so a material's shader field
///          is never left pointing at something that doesn't exist. The live
///          preview is a CPU-baked lit sphere (see PreviewIcons.hpp's
///          bakeLitSpherePixels(), the same one ResourceBrowserPanel already
///          uses for material thumbnails), re-baked only when the Albedo color
///          actually changes - deliberately NOT a full offscreen 3D render via
///          Aello_GUI::AssetPreviewLayer: that would need to fully
///          teardown/rebuild a Vulkan pipeline (including a renderer.waitIdle()
///          stall) on every single field edit, which would visibly stutter
///          while dragging a slider. A true 3D preview (shader/texture-aware,
///          not just albedo-tinted) is a reasonable future upgrade, not
///          attempted here.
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

    /// @brief Fired right after a successful Save - see setOnSaved()
    std::function<void()> mOnSaved;

    /// @brief Open ShaderPickerModal for `stage`, writing whatever it resolves
    ///        to into `buffer` (as a "shaders/<file>" project-relative string,
    ///        matching MaterialData's own path convention) and firing
    ///        mOnShaderChosen with the picker's own (absolute) result
    void requestShaderPick(std::array<char, 256>& buffer, ShaderPickerModal::Stage stage);

    /// @brief Re-bake mPreviewAtlas/mPreviewTextureId from mEditData.albedo -
    ///        call once on select(), then again only when Albedo actually edits
    void rebakePreview();

public:
    /// @param resourceManager Used to build the preview's own texture asset -
    ///                        must outlive this panel
    /// @param renderer Used to build the preview's own thumbnail atlas - must
    ///                 outlive this panel
    void setup(ResourceManager& resourceManager, IRenderer& renderer) {
        mResourceManager = &resourceManager;
        mRenderer = &renderer;
    }

    /// @brief Set the currently open project's directory - shader field
    ///        pickers list/create under its shaders/ subdirectory
    /// @param dir The open project's root directory
    void setProjectDirectory(const std::filesystem::path& dir) {
        mProjectDir = dir;
    }

    /// @brief Get whether a material is currently selected - ChromeLayer uses
    ///        this to decide whether Material mode is even selectable
    bool hasSelection() const {
        return mSelected != nullptr;
    }

    /// @brief Select `material` for editing - takes a fresh working copy of its
    ///        current data and re-bakes the preview immediately
    /// @param material A loaded material asset
    void select(std::shared_ptr<IMaterialAsset> material);

    /// @brief Set the callback fired when a shader field's picker resolves to a
    ///        chosen/created shader - wired by ChromeLayer to
    ///        ShaderEditorPanel::openFromCompiledPath() (plus switching the
    ///        left-panel mode to Shader)
    /// @param callback Takes the resolved shader's compiled .spv path
    void setOnShaderChosen(std::function<void(const std::filesystem::path&)> callback) {
        mOnShaderChosen = std::move(callback);
    }

    /// @brief Set the callback fired when a shader field's Edit button is
    ///        clicked - wired by ChromeLayer to ShaderEditorPanel::
    ///        openFromCompiledPath() plus switching the left-panel mode to
    ///        Shader (unlike picking a new shader via Select, jumping to edit
    ///        the one already assigned is an explicit "go there now" action)
    /// @param callback Takes the field's currently-assigned .spv path
    void setOnEditCurrentShaderRequested(std::function<void(const std::filesystem::path&)> callback) {
        mOnEditCurrentShaderRequested = std::move(callback);
    }

    /// @brief Set the callback fired right after a successful Save - wired by
    ///        ChromeLayer to ResourceBrowserPanel::refresh(), so the Resources
    ///        panel's own material thumbnail (a separate CPU bake from this
    ///        panel's own preview) picks up the edit instead of staying stale
    ///        until something else happens to trigger a refresh
    void setOnSaved(std::function<void()> callback) {
        mOnSaved = std::move(callback);
    }

    /// @brief Draw this panel's content into the currently-open ImGui window -
    ///        call once per frame, only while ChromeLayer's left-panel mode is
    ///        Material (see this class's own doc comment)
    void drawContent();
};

} // namespace Aello::Edit
