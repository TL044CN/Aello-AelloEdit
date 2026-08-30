/**
 * @file MaterialEditorPanel.cpp
 * @author Shodan
 * @brief Editor over a selected material's fields, embedded in ChromeLayer's
 *        unified left-side property panel
 * @version 0.2
 * @date 2026-08-29
 *
 * @copyright Copyright (c) 2026
 *
 */
#include "AelloEdit/Panels/MaterialEditorPanel.hpp"

#include <Aello/Core/Logger.hpp>
#include <Aello/Platform/Vulkan/VulkanTexture.hpp>
#include <Aello/Renderer/IRenderer.hpp>
#include <Aello/Resource/ITextureAsset.hpp>
#include <Aello/Resource/ResourceManager.hpp>

#include <imgui.h>

#include <backends/imgui_impl_vulkan.h>

#include <glm/glm.hpp>

#include <algorithm>
#include <cstring>

namespace {

void copyToBuffer(std::array<char, 256>& buffer, const std::string& text) {
    std::size_t n = std::min(text.size(), buffer.size() - 1);
    std::memcpy(buffer.data(), text.data(), n);
    buffer[n] = '\0';
}

} // namespace

namespace Aello::Edit {

void MaterialEditorPanel::select(std::shared_ptr<IMaterialAsset> material) {
    mSelected = std::move(material);
    if (not mSelected) return;

    mEditData = *mSelected->getData();
    mDirty = false;
    copyToBuffer(mVertexShaderBuf, mEditData.vertexShaderPath);
    copyToBuffer(mFragmentShaderBuf, mEditData.fragmentShaderPath);
    rebakePreview();
}

void MaterialEditorPanel::requestShaderPick(std::array<char, 256>& buffer, ShaderPickerModal::Stage stage) {
    std::array<char, 256>* target = &buffer;
    ShaderPickerModal::request(mProjectDir / "shaders", stage, [this, target](std::filesystem::path spvPath) {
        std::filesystem::path relative = std::filesystem::path("shaders") / spvPath.filename();
        copyToBuffer(*target, relative.string());
        mDirty = true;
        if (mOnShaderChosen) mOnShaderChosen(spvPath);
    });
}

void MaterialEditorPanel::rebakePreview() {
    if (not mResourceManager || not mRenderer) return;

    Aello::GUI::DebugPreviewAtlas atlas;
    auto pixels = bakeLitSpherePixels(cePreviewSizePx, glm::vec3(mEditData.albedo), mEditData.roughness,
                                      mEditData.metallic, mEditData.emissive);
    auto texture = std::make_shared<ITextureAsset>(cePreviewSizePx, cePreviewSizePx, ITexture::Format::RGBA8,
                                                   std::move(pixels), mResourceManager->getImageDecoders());
    atlas.addSource("preview", texture, glm::uvec2(cePreviewSizePx, cePreviewSizePx));
    Aello::GUI::DebugPreviewAtlasHandle newHandle = atlas.build(*mRenderer);
    mPreviewUv = atlas.getRegion("preview");

    if (mPreviewTextureId != VK_NULL_HANDLE) {
        ImGui_ImplVulkan_RemoveTexture(mPreviewTextureId);
        mPreviewTextureId = VK_NULL_HANDLE;
    }
    mPreviewAtlas = newHandle;
}

void MaterialEditorPanel::drawContent() {
    if (not mSelected) {
        ImGui::TextDisabled("No material selected.");
        return;
    }

    ImGui::TextUnformatted(mSelected->getPath().filename().string().c_str());
    ImGui::Separator();

    bool changed = false;
    bool previewChanged = false;

    ImGui::TextUnformatted("Vertex Shader:");
    ImGui::SameLine();
    ImGui::TextDisabled("%s", mVertexShaderBuf.data());
    if (ImGui::SmallButton("Select##VertexShader"))
        requestShaderPick(mVertexShaderBuf, ShaderPickerModal::Stage::Vertex);
    ImGui::SameLine();
    if (ImGui::SmallButton("Edit##VertexShader") && mOnEditCurrentShaderRequested) {
        mOnEditCurrentShaderRequested(mVertexShaderBuf.data());
    }

    ImGui::TextUnformatted("Fragment Shader:");
    ImGui::SameLine();
    ImGui::TextDisabled("%s", mFragmentShaderBuf.data());
    if (ImGui::SmallButton("Select##FragmentShader")) {
        requestShaderPick(mFragmentShaderBuf, ShaderPickerModal::Stage::Fragment);
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("Edit##FragmentShader") && mOnEditCurrentShaderRequested) {
        mOnEditCurrentShaderRequested(mFragmentShaderBuf.data());
    }

    static const char* cCullModeNames[] = {"None", "Front", "Back", "FrontAndBack"};
    int cullIndex = static_cast<int>(mEditData.cullMode);
    if (ImGui::Combo("Cull Mode", &cullIndex, cCullModeNames, 4)) {
        mEditData.cullMode = static_cast<CullMode>(cullIndex);
        changed = true;
    }

    static const char* cBlendModeNames[] = {"None", "Alpha", "Additive"};
    int blendIndex = static_cast<int>(mEditData.blendMode);
    if (ImGui::Combo("Blend Mode", &blendIndex, cBlendModeNames, 3)) {
        mEditData.blendMode = static_cast<BlendMode>(blendIndex);
        changed = true;
    }

    static const char* cFrontFaceNames[] = {"Clockwise", "CounterClockwise"};
    int frontFaceIndex = static_cast<int>(mEditData.frontFace);
    if (ImGui::Combo("Front Face", &frontFaceIndex, cFrontFaceNames, 2)) {
        mEditData.frontFace = static_cast<MeshDirection>(frontFaceIndex);
        changed = true;
    }

    if (ImGui::Checkbox("Depth Test", &mEditData.depthTest)) changed = true;
    ImGui::SameLine();
    if (ImGui::Checkbox("Depth Write", &mEditData.depthWrite)) changed = true;

    ImGui::Separator();

    if (ImGui::ColorEdit4("Albedo", &mEditData.albedo.x)) {
        changed = true;
        previewChanged = true;
    }
    if (ImGui::SliderFloat("Roughness", &mEditData.roughness, 0.0f, 1.0f)) {
        changed = true;
        previewChanged = true;
    }
    if (ImGui::SliderFloat("Metallic", &mEditData.metallic, 0.0f, 1.0f)) {
        changed = true;
        previewChanged = true;
    }
    if (ImGui::ColorEdit3("Emissive", &mEditData.emissive.x, ImGuiColorEditFlags_Float | ImGuiColorEditFlags_HDR)) {
        changed = true;
        previewChanged = true;
    }

    if (changed) mDirty = true;
    if (previewChanged) rebakePreview();

    ImGui::Separator();
    ImGui::BeginDisabled(not mDirty);
    if (ImGui::Button("Save")) {
        mEditData.vertexShaderPath = mVertexShaderBuf.data();
        mEditData.fragmentShaderPath = mFragmentShaderBuf.data();
        try {
            mSelected->save(mEditData);
            mDirty = false;
            if (mOnSaved) mOnSaved(mSelected->getPath());
        } catch (const std::exception& e) {
            AELLO_LOG_WARNING("MaterialEditorPanel", "Failed to save {}: {}", mSelected->getPath().string(), e.what());
        }
    }
    ImGui::EndDisabled();

    ImGui::Separator();
    ImGui::TextDisabled("Preview");
    if (mPreviewTextureId == VK_NULL_HANDLE && mPreviewAtlas.texture) {
        auto& vulkanTexture = dynamic_cast<VulkanTexture&>(*mPreviewAtlas.texture);
        mPreviewTextureId = ImGui_ImplVulkan_AddTexture(vulkanTexture.getSampler(), vulkanTexture.getImageView(),
                                                        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    }
    if (mPreviewTextureId != VK_NULL_HANDLE) {
        ImVec2 uv0(mPreviewUv.offset.x, mPreviewUv.offset.y);
        ImVec2 uv1(mPreviewUv.offset.x + mPreviewUv.scale.x, mPreviewUv.offset.y + mPreviewUv.scale.y);
        ImGui::Image(reinterpret_cast<ImTextureID>(mPreviewTextureId), ImVec2(96.0f, 96.0f), uv0, uv1);
    }
}

} // namespace Aello::Edit
