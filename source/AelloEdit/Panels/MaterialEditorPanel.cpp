/**
 * @file MaterialEditorPanel.cpp
 * @author Shodan
 * @brief Editor over a selected material's fields, embedded in ChromeLayer's
 *        unified left-side property panel
 * @version 0.4
 * @date 2026-08-30
 *
 * @copyright Copyright (c) 2026
 *
 */
#include "AelloEdit/Panels/MaterialEditorPanel.hpp"

#include "AelloEdit/PanelUtil.hpp"
#include "AelloEdit/Panels/TexturePickerModal.hpp"

#include <Aello_GUI/Debug/AssetPreviewLayer.hpp>

#include <Aello/Core/Logger.hpp>
#include <Aello/Platform/Vulkan/VulkanTexture.hpp>
#include <Aello/Renderer/IRenderTarget.hpp>
#include <Aello/Renderer/IRenderer.hpp>
#include <Aello/Renderer/IShader.hpp>
#include <Aello/Resource/AssetId.hpp>
#include <Aello/Resource/IShaderAsset.hpp>
#include <Aello/Resource/ResourceManager.hpp>

#include <imgui.h>

#include <backends/imgui_impl_vulkan.h>

#include <glm/glm.hpp>

#include <algorithm>
#include <cstring>
#include <exception>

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
    copyToBuffer(mVertexShaderBuf, mEditData.vertexShader);
    copyToBuffer(mFragmentShaderBuf, mEditData.fragmentShader);
    refreshTextureSlots();
    requestPreview();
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

void MaterialEditorPanel::refreshTextureSlots() {
    mTextureSlots.clear();
    if (not mResourceManager || not mRenderer) return;

    auto collect = [this](const std::string& shaderPath, IShader::Stage stage) {
        try {
            auto asset = mResourceManager->load<IShaderAsset>(AssetId::fromString(shaderPath), stage);
            for (const TextureBinding& binding : asset->instantiate(*mRenderer)->getTextureBindings()) {
                if (binding.set != 1) continue;
                bool known = std::any_of(mTextureSlots.begin(), mTextureSlots.end(), [&](const auto& slot) {
                    return slot.first == binding.name;
                });
                if (not known) mTextureSlots.emplace_back(binding.name, binding.shape);
            }
        } catch (const std::exception& e) {
            AELLO_LOG_WARNING("MaterialEditorPanel", "Could not reflect texture bindings from {}: {}", shaderPath,
                              e.what());
        }
    };
    collect(mEditData.vertexShader, IShader::Stage::Vertex);
    collect(mEditData.fragmentShader, IShader::Stage::Fragment);
}

void MaterialEditorPanel::requestPreview() {
    if (mPreviewLayer && mRenderer && mSelected) {
        mPreviewLayer->previewMaterial(*mRenderer, mSelected);
    }
}

bool MaterialEditorPanel::drawTextureSection() {
    if (not ImGui::CollapsingHeader("Textures", ImGuiTreeNodeFlags_DefaultOpen)) return false;

    if (mTextureSlots.empty()) {
        ImGui::TextDisabled("This material's shaders declare no texture bindings.");
        return false;
    }

    bool changed = false;
    for (const auto& [name, shape] : mTextureSlots) {
        ImGui::PushID(name.c_str());

        std::string label = shape == TextureShape::Cube ? name + " (Cube)" : name;
        ImGui::TextUnformatted(label.c_str());

        std::string current;
        bool currentIsId = mEditData.textureRefsById.contains(name);
        std::string currentTooltip;
        if (auto path = mEditData.texturePaths.find(name); path != mEditData.texturePaths.end()) {
            current = currentIsId ? "(id) " + path->second : path->second;
            if (currentIsId) {
                if (auto sub = mResourceManager->findSubAsset(path->second)) {
                    currentTooltip = sub->ownerPath.string();
                } else if (auto resolved = mResourceManager->getAssetPath(path->second)) {
                    currentTooltip = resolved->string();
                }
            }
        } else if (auto ref = mEditData.atlasTextureRefs.find(name); ref != mEditData.atlasTextureRefs.end()) {
            current = "(atlas) " + ref->second.atlas.value_or("engine") + " / " +
                      ref->second.region.value_or(ref->second.animation.value_or("?"));
        }
        ImGui::SameLine();
        ImGui::TextDisabled("%s", current.empty() ? "(flat)" : current.c_str());
        if (not currentTooltip.empty() && ImGui::IsItemHovered()) {
            ImGui::SetTooltip("%s", currentTooltip.c_str());
        }

        if (ImGui::SmallButton("Select")) {
            std::string slot = name;
            TexturePickerModal::request(*mResourceManager, mProjectDir, current,
                                        [this, slot](std::string chosen, bool isId) {
                                            mEditData.atlasTextureRefs.erase(slot);
                                            if (chosen.empty()) {
                                                mEditData.texturePaths.erase(slot);
                                                mEditData.textureRefsById.erase(slot);
                                            } else {
                                                mEditData.texturePaths[slot] = std::move(chosen);
                                                if (isId)
                                                    mEditData.textureRefsById.insert(slot);
                                                else
                                                    mEditData.textureRefsById.erase(slot);
                                            }
                                            mDirty = true;
                                            mLivePreviewPending = true;
                                        });
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("Clear")) {
            mEditData.texturePaths.erase(name);
            mEditData.textureRefsById.erase(name);
            mEditData.atlasTextureRefs.erase(name);
            mEditData.textureFilters.erase(name);
            mEditData.textureAtlasGrids.erase(name);
            mEditData.textureRepeat.erase(name);
            mEditData.textureOffset.erase(name);
            changed = true;
        }

        int filterIndex =
            mEditData.textureFilters.count(name) && mEditData.textureFilters.at(name) == ITexture::Filter::Nearest ? 1
                                                                                                                   : 0;
        const char* cFilterNames[] = {"Linear", "Nearest"};
        ImGui::SetNextItemWidth(120.0f);
        if (ImGui::Combo("Filter", &filterIndex, cFilterNames, 2)) {
            mEditData.textureFilters[name] = filterIndex == 1 ? ITexture::Filter::Nearest : ITexture::Filter::Linear;
            changed = true;
        }

        int grid[2] = {0, 0};
        if (auto it = mEditData.textureAtlasGrids.find(name); it != mEditData.textureAtlasGrids.end()) {
            grid[0] = static_cast<int>(it->second.x);
            grid[1] = static_cast<int>(it->second.y);
        }
        ImGui::SetNextItemWidth(120.0f);
        if (ImGui::InputInt2("Grid cols,rows", grid)) {
            if (grid[0] > 0 && grid[1] > 0)
                mEditData.textureAtlasGrids[name] =
                    glm::uvec2(static_cast<uint32_t>(grid[0]), static_cast<uint32_t>(grid[1]));
            else
                mEditData.textureAtlasGrids.erase(name);
            changed = true;
        }

        float repeat[2] = {1.0f, 1.0f};
        if (auto it = mEditData.textureRepeat.find(name); it != mEditData.textureRepeat.end()) {
            repeat[0] = it->second.x;
            repeat[1] = it->second.y;
        }
        ImGui::SetNextItemWidth(160.0f);
        if (ImGui::InputFloat2("Repeat", repeat)) {
            if (repeat[0] != 1.0f || repeat[1] != 1.0f)
                mEditData.textureRepeat[name] = glm::vec2(repeat[0], repeat[1]);
            else
                mEditData.textureRepeat.erase(name);
            changed = true;
        }

        float offset[2] = {0.0f, 0.0f};
        if (auto it = mEditData.textureOffset.find(name); it != mEditData.textureOffset.end()) {
            offset[0] = it->second.x;
            offset[1] = it->second.y;
        }
        ImGui::SetNextItemWidth(160.0f);
        if (ImGui::InputFloat2("Offset", offset)) {
            if (offset[0] != 0.0f || offset[1] != 0.0f)
                mEditData.textureOffset[name] = glm::vec2(offset[0], offset[1]);
            else
                mEditData.textureOffset.erase(name);
            changed = true;
        }

        ImGui::Separator();
        ImGui::PopID();
    }
    return changed;
}

void MaterialEditorPanel::drawPreview() {
    if (not mPreviewLayer) return;

    ImGui::Separator();
    ImGui::TextDisabled("Preview");

    using Aello::GUI::AssetPreviewPrimitive;
    bool isCube = mPreviewLayer->getPrimitive() == AssetPreviewPrimitive::Cube;
    if (ImGui::RadioButton("Sphere", not isCube)) mPreviewLayer->setPrimitive(AssetPreviewPrimitive::Sphere);
    ImGui::SameLine();
    if (ImGui::RadioButton("Cube", isCube)) mPreviewLayer->setPrimitive(AssetPreviewPrimitive::Cube);

    const std::shared_ptr<IRenderTarget>& target = mPreviewLayer->getRenderTarget();
    if (not target) return;

    if (mPreviewTextureId == VK_NULL_HANDLE) {
        auto& texture = dynamic_cast<VulkanTexture&>(target->getTexture());
        mPreviewTextureId = ImGui_ImplVulkan_AddTexture(texture.getSampler(), texture.getImageView(),
                                                        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    }
    if (mPreviewTextureId != VK_NULL_HANDLE) {
        constexpr float cePreviewSizePx = 220.0f;
        centerNextItemHorizontally(cePreviewSizePx);
        ImGui::Image(reinterpret_cast<ImTextureID>(mPreviewTextureId), ImVec2(cePreviewSizePx, cePreviewSizePx));
    }
}

void MaterialEditorPanel::drawContent() {
    if (not mSelected) {
        ImGui::TextDisabled("No material selected.");
        return;
    }

    ImGui::TextUnformatted(mSelected->getPath().filename().string().c_str());
    ImGui::Separator();

    bool changed = false;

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
        mEditData.frontFace = static_cast<WindingOrder>(frontFaceIndex);
        changed = true;
    }

    if (ImGui::Checkbox("Depth Test", &mEditData.depthTest)) changed = true;
    ImGui::SameLine();
    if (ImGui::Checkbox("Depth Write", &mEditData.depthWrite)) changed = true;

    ImGui::Separator();

    if (ImGui::ColorEdit4("Albedo", &mEditData.albedo.x)) changed = true;
    if (ImGui::SliderFloat("Roughness", &mEditData.roughness, 0.0f, 1.0f)) changed = true;
    if (ImGui::SliderFloat("Metallic", &mEditData.metallic, 0.0f, 1.0f)) changed = true;
    if (ImGui::ColorEdit3("Emissive", &mEditData.emissive.x, ImGuiColorEditFlags_Float | ImGuiColorEditFlags_HDR))
        changed = true;

    ImGui::Separator();
    if (drawTextureSection()) changed = true;

    if (changed) mDirty = true;

    // Live preview: adopt the unsaved edits into the material in memory (not on
    // disk - see IMaterialAsset::updateData()) and rebuild the preview, so a
    // freshly-picked texture / tweaked scalar shows immediately instead of only
    // after Save.
    if ((changed || mLivePreviewPending) && mSelected) {
        mLivePreviewPending = false;
        mEditData.vertexShader = mVertexShaderBuf.data();
        mEditData.fragmentShader = mFragmentShaderBuf.data();
        mSelected->updateData(mEditData);
        requestPreview();
    }

    ImGui::Separator();
    ImGui::BeginDisabled(not mDirty);
    if (ImGui::Button("Save")) {
        mEditData.vertexShader = mVertexShaderBuf.data();
        mEditData.fragmentShader = mFragmentShaderBuf.data();
        try {
            mSelected->save(mEditData);
            mDirty = false;
            refreshTextureSlots();
            requestPreview();
            if (mOnSaved) mOnSaved(mSelected->getPath());
        } catch (const std::exception& e) {
            AELLO_LOG_WARNING("MaterialEditorPanel", "Failed to save {}: {}", mSelected->getPath().string(), e.what());
        }
    }
    ImGui::EndDisabled();

    drawPreview();
}

} // namespace Aello::Edit
