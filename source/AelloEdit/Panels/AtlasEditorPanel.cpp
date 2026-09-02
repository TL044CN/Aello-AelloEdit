/**
 * @file AtlasEditorPanel.cpp
 * @author Shodan
 * @brief Modal window to build a new texture atlas - a grid overlaid on an
 *        imported texture, with named tile cells and named animation lines
 * @version 0.1
 * @date 2026-08-30
 *
 * @copyright Copyright (c) 2026
 *
 */
#include "AelloEdit/Panels/AtlasEditorPanel.hpp"

#include "AelloEdit/ProjectLayout.hpp"

#include <Aello/Core/Logger.hpp>
#include <Aello/Platform/Vulkan/VulkanTexture.hpp>
#include <Aello/Renderer/IPipeline.hpp>
#include <Aello/Renderer/IRenderer.hpp>
#include <Aello/Renderer/IShader.hpp>
#include <Aello/Renderer/PipelineDesc.hpp>
#include <Aello/Resource/AssetId.hpp>
#include <Aello/Resource/ITextureAsset.hpp>
#include <Aello/Resource/ResourceManager.hpp>

#include <imgui.h>

#include <backends/imgui_impl_vulkan.h>

#include <algorithm>
#include <cstring>

namespace {

void copyToBuffer(std::array<char, 128>& buffer, const std::string& text) {
    std::size_t n = std::min(text.size(), buffer.size() - 1);
    std::memcpy(buffer.data(), text.data(), n);
    buffer[n] = '\0';
}

/// @brief Apply the atlas-editor id-marker convention to a name typed into a
///        Tile/Line name field: a name the user already marked ("$x" / "#x") is
///        kept as-is; a bare name that replaces an existing bare id stays bare
///        (don't silently promote a hand-written manifest's ids); any other bare
///        name is made relative ("$name", which resolves to "<atlasStem>.name").
std::string markAtlasMemberId(const std::string& entered, const std::string& existingId) {
    if (entered.empty() || entered.front() == '$' || entered.front() == '#') return entered;
    bool existingIsBare = not existingId.empty() && existingId.front() != '$' && existingId.front() != '#';
    return existingIsBare ? entered : "$" + entered;
}

} // namespace

namespace Aello::Edit {

void AtlasEditorPanel::open(const std::filesystem::path& texturePath) {
    if (not mResourceManager or not mRenderer) return;

    try {
        mTexture = mResourceManager->load<ITextureAsset>(texturePath);
    } catch (const std::exception& e) {
        AELLO_LOG_WARNING("AtlasEditorPanel", "Failed to load texture {}: {}", texturePath.string(), e.what());
        return;
    }

    mImagePathForXml = ProjectLayout::canonicalAssetRef(texturePath, mProjectDir);
    mTileWidth = 16;
    mTileHeight = 16;
    mTiles.clear();
    mLines.clear();
    mMode = Mode::NameTile;
    mPendingTileCell.reset();
    mLineStartCell.reset();
    mPendingLineRange.reset();
    mSaveNameBuf = {};
    mEditPath.clear();

    rebuildPreviewTexture();

    mOpen = true;
    mOpenRequested = true;
}

void AtlasEditorPanel::openExisting(const std::filesystem::path& atlasXmlPath) {
    if (not mResourceManager or not mRenderer) return;

    std::optional<AtlasManifestSpec> spec;
    try {
        spec = ITextureAtlasAsset::readManifestSpec(atlasXmlPath);
    } catch (const std::exception& e) {
        AELLO_LOG_WARNING("AtlasEditorPanel", "Can't read atlas {}: {}", atlasXmlPath.string(), e.what());
        return;
    }
    if (not spec) {
        AELLO_LOG_WARNING("AtlasEditorPanel",
                          "Atlas {} uses features this editor can't round-trip (multiple images, explicit frame "
                          "lists) - edit it by hand",
                          atlasXmlPath.string());
        return;
    }

    try {
        mTexture = mResourceManager->load<ITextureAsset>(AssetId::fromString(spec->imagePath));
    } catch (const std::exception& e) {
        AELLO_LOG_WARNING("AtlasEditorPanel", "Failed to load atlas source image {}: {}", spec->imagePath, e.what());
        return;
    }

    mImagePathForXml = spec->imagePath;
    mTileWidth = static_cast<int>(spec->tileWidth);
    mTileHeight = static_cast<int>(spec->tileHeight);
    mTiles = spec->tiles;
    mLines = spec->lines;
    mMode = Mode::NameTile;
    mPendingTileCell.reset();
    mLineStartCell.reset();
    mPendingLineRange.reset();
    mSaveNameBuf = {};
    copyToBuffer(mSaveNameBuf, atlasXmlPath.stem().string());
    mEditPath = atlasXmlPath;

    rebuildPreviewTexture();

    mOpen = true;
    mOpenRequested = true;
}

void AtlasEditorPanel::ensurePreviewPipeline() {
    if (mPreviewPipeline) return;

    auto vertexShader = mRenderer->loadShader(IShader::Stage::Vertex, AssetId{"shader.aello_gui_world_quad_vert"});
    auto fragmentShader = mRenderer->loadShader(IShader::Stage::Fragment, AssetId{"shader.aello_gui_world_quad_frag"});
    PipelineDesc desc = PipelineDesc{}.withShader(vertexShader).withShader(fragmentShader);
    mPreviewPipeline = mRenderer->createPipeline(desc);
}

void AtlasEditorPanel::rebuildPreviewTexture() {
    if (not mTexture) return;
    ensurePreviewPipeline();

    if (mPreviewTextureId != VK_NULL_HANDLE) {
        ImGui_ImplVulkan_RemoveTexture(mPreviewTextureId);
        mPreviewTextureId = VK_NULL_HANDLE;
    }

    mPreviewTexture = mTexture->instantiate(*mPreviewPipeline, "diffuseTexture", ITexture::Filter::Nearest);
    auto& vulkanTexture = dynamic_cast<VulkanTexture&>(*mPreviewTexture);
    mPreviewTextureId = ImGui_ImplVulkan_AddTexture(vulkanTexture.getSampler(), vulkanTexture.getImageView(),
                                                    VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
}

void AtlasEditorPanel::drawCanvas() {
    if (not mTexture or mPreviewTextureId == VK_NULL_HANDLE) {
        ImGui::TextDisabled("No texture.");
        return;
    }

    float textureWidth = static_cast<float>(mTexture->getWidth());
    float textureHeight = static_cast<float>(mTexture->getHeight());
    float availWidth = ImGui::GetContentRegionAvail().x;
    float scale = availWidth / textureWidth;
    ImVec2 imageSize(textureWidth * scale, textureHeight * scale);

    ImVec2 imagePos = ImGui::GetCursorScreenPos();
    ImGui::Image(reinterpret_cast<ImTextureID>(mPreviewTextureId), imageSize);

    ImGui::SetCursorScreenPos(imagePos);
    ImGui::InvisibleButton("##AtlasCanvas", imageSize);
    bool hovered = ImGui::IsItemHovered();

    int cols = mTileWidth > 0 ? std::max(1, static_cast<int>(textureWidth) / mTileWidth) : 0;
    int rows = mTileHeight > 0 ? std::max(1, static_cast<int>(textureHeight) / mTileHeight) : 0;
    ImDrawList* drawList = ImGui::GetWindowDrawList();

    if (cols > 0 && rows > 0) {
        float cellW = imageSize.x / static_cast<float>(cols);
        float cellH = imageSize.y / static_cast<float>(rows);

        for (int c = 0; c <= cols; ++c) {
            float x = imagePos.x + cellW * static_cast<float>(c);
            drawList->AddLine(ImVec2(x, imagePos.y), ImVec2(x, imagePos.y + imageSize.y), IM_COL32(255, 255, 255, 60));
        }
        for (int r = 0; r <= rows; ++r) {
            float y = imagePos.y + cellH * static_cast<float>(r);
            drawList->AddLine(ImVec2(imagePos.x, y), ImVec2(imagePos.x + imageSize.x, y), IM_COL32(255, 255, 255, 60));
        }

        for (const AtlasManifestTile& tile : mTiles) {
            ImVec2 cellMin(imagePos.x + cellW * static_cast<float>(tile.col),
                           imagePos.y + cellH * static_cast<float>(tile.row));
            ImVec2 cellMax(cellMin.x + cellW, cellMin.y + cellH);
            drawList->AddRectFilled(cellMin, cellMax, IM_COL32(80, 180, 80, 90));
            drawList->AddText(ImVec2(cellMin.x + 2.0f, cellMin.y + 2.0f), IM_COL32(255, 255, 255, 255),
                              tile.id.c_str());
        }

        for (const AtlasManifestLine& line : mLines) {
            for (uint32_t i = 0; i < line.frameCount; ++i) {
                ImVec2 cellMin(imagePos.x + cellW * static_cast<float>(line.startCol + i),
                               imagePos.y + cellH * static_cast<float>(line.row));
                ImVec2 cellMax(cellMin.x + cellW, cellMin.y + cellH);
                drawList->AddRect(cellMin, cellMax, IM_COL32(80, 140, 220, 220), 0.0f, 0, 2.0f);
            }
            ImVec2 labelPos(imagePos.x + cellW * static_cast<float>(line.startCol),
                            imagePos.y + cellH * static_cast<float>(line.row) + cellH - 14.0f);
            drawList->AddText(labelPos, IM_COL32(140, 200, 255, 255), line.id.c_str());
        }

        if (mLineStartCell) {
            ImVec2 cellMin(imagePos.x + cellW * static_cast<float>(mLineStartCell->first),
                           imagePos.y + cellH * static_cast<float>(mLineStartCell->second));
            ImVec2 cellMax(cellMin.x + cellW, cellMin.y + cellH);
            drawList->AddRect(cellMin, cellMax, IM_COL32(255, 140, 0, 255), 0.0f, 0, 3.0f);
        }

        if (hovered) {
            ImVec2 mouse = ImGui::GetMousePos();
            int cellCol = std::clamp(static_cast<int>((mouse.x - imagePos.x) / cellW), 0, cols - 1);
            int cellRow = std::clamp(static_cast<int>((mouse.y - imagePos.y) / cellH), 0, rows - 1);
            auto hoveredCell = std::make_pair(static_cast<uint32_t>(cellCol), static_cast<uint32_t>(cellRow));

            ImVec2 hoverMin(imagePos.x + cellW * static_cast<float>(cellCol),
                            imagePos.y + cellH * static_cast<float>(cellRow));
            ImVec2 hoverMax(hoverMin.x + cellW, hoverMin.y + cellH);
            drawList->AddRect(hoverMin, hoverMax, IM_COL32(255, 220, 80, 255), 0.0f, 0, 2.0f);

            if (mMode == Mode::DefineLine && mLineStartCell && mLineStartCell->second == hoveredCell.second) {
                uint32_t a = std::min(mLineStartCell->first, hoveredCell.first);
                uint32_t b = std::max(mLineStartCell->first, hoveredCell.first);
                ImVec2 runMin(imagePos.x + cellW * static_cast<float>(a), hoverMin.y);
                ImVec2 runMax(imagePos.x + cellW * static_cast<float>(b + 1), hoverMax.y);
                drawList->AddRectFilled(runMin, runMax, IM_COL32(80, 140, 220, 60));
            }

            if (ImGui::IsMouseClicked(ImGuiMouseButton_Right)) mLineStartCell.reset();

            if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                if (mMode == Mode::NameTile) {
                    mPendingTileCell = hoveredCell;
                    mTileNameBuf = {};
                    for (const AtlasManifestTile& tile : mTiles) {
                        if (tile.col == hoveredCell.first && tile.row == hoveredCell.second) {
                            copyToBuffer(mTileNameBuf, tile.id);
                            break;
                        }
                    }
                    mTileNamePopupRequested = true;
                } else if (not mLineStartCell) {
                    mLineStartCell = hoveredCell;
                } else if (mLineStartCell->second == hoveredCell.second) {
                    uint32_t a = std::min(mLineStartCell->first, hoveredCell.first);
                    uint32_t b = std::max(mLineStartCell->first, hoveredCell.first);
                    mPendingLineRange = std::make_pair(a, hoveredCell.second);
                    mPendingLineCount = b - a + 1;
                    mLineNameBuf = {};
                    mLineFrameDuration = 0.1f;
                    mLineLoop = true;
                    mLineNamePopupRequested = true;
                    mLineStartCell.reset();
                } else {
                    mLineStartCell = hoveredCell;
                }
            }
        }
    }

    if (mTileNamePopupRequested) {
        ImGui::OpenPopup("Name Tile");
        mTileNamePopupRequested = false;
    }
    if (ImGui::BeginPopupModal("Name Tile", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        if (mPendingTileCell) ImGui::Text("Cell (col %u, row %u)", mPendingTileCell->first, mPendingTileCell->second);
        ImGui::SetNextItemWidth(200.0f);
        bool confirmed =
            ImGui::InputText("Name", mTileNameBuf.data(), mTileNameBuf.size(), ImGuiInputTextFlags_EnterReturnsTrue);
        ImGui::TextDisabled("$name / bare = relative (<atlas>.name),  #name = absolute");
        if ((ImGui::Button("Confirm") || confirmed) && mPendingTileCell) {
            std::string name = mTileNameBuf.data();
            if (not name.empty()) {
                auto it = std::find_if(mTiles.begin(), mTiles.end(), [&](const AtlasManifestTile& tile) {
                    return tile.col == mPendingTileCell->first && tile.row == mPendingTileCell->second;
                });
                if (it != mTiles.end())
                    it->id = markAtlasMemberId(name, it->id);
                else
                    mTiles.push_back({markAtlasMemberId(name, {}), mPendingTileCell->first, mPendingTileCell->second});
            }
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }

    if (mLineNamePopupRequested) {
        ImGui::OpenPopup("Define Animation Line");
        mLineNamePopupRequested = false;
    }
    if (ImGui::BeginPopupModal("Define Animation Line", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        if (mPendingLineRange) {
            ImGui::Text("Row %u, columns %u..%u (%u frames)", mPendingLineRange->second, mPendingLineRange->first,
                        mPendingLineRange->first + mPendingLineCount - 1, mPendingLineCount);
        }
        ImGui::SetNextItemWidth(200.0f);
        bool confirmed =
            ImGui::InputText("Name", mLineNameBuf.data(), mLineNameBuf.size(), ImGuiInputTextFlags_EnterReturnsTrue);
        ImGui::SetNextItemWidth(200.0f);
        ImGui::InputFloat("Frame Duration (s)", &mLineFrameDuration, 0.01f, 0.1f, "%.3f");
        ImGui::Checkbox("Loop", &mLineLoop);
        ImGui::TextDisabled("$name / bare = relative (<atlas>.name),  #name = absolute");
        if ((ImGui::Button("Confirm") || confirmed) && mPendingLineRange) {
            std::string name = markAtlasMemberId(mLineNameBuf.data(), {});
            if (not name.empty()) {
                mLines.push_back({name, mPendingLineRange->second, mPendingLineRange->first, mPendingLineCount,
                                  mLineFrameDuration, mLineLoop});
            }
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
}

void AtlasEditorPanel::drawSidebar() {
    ImGui::TextWrapped("%s", mImagePathForXml.c_str());
    ImGui::Separator();

    ImGui::SetNextItemWidth(100.0f);
    ImGui::InputInt("Tile Width (px)", &mTileWidth);
    ImGui::SetNextItemWidth(100.0f);
    ImGui::InputInt("Tile Height (px)", &mTileHeight);
    mTileWidth = std::max(1, mTileWidth);
    mTileHeight = std::max(1, mTileHeight);

    ImGui::Separator();
    if (ImGui::RadioButton("Name Tile", mMode == Mode::NameTile)) {
        mMode = Mode::NameTile;
        mLineStartCell.reset();
    }
    ImGui::SameLine();
    if (ImGui::RadioButton("Define Line", mMode == Mode::DefineLine)) mMode = Mode::DefineLine;
    if (mMode == Mode::DefineLine) {
        ImGui::TextDisabled(mLineStartCell ? "Click the run's last cell (same row) - right-click to cancel"
                                           : "Click the run's first cell");
    }

    const std::string atlasStem = mEditPath.empty() ? std::string(mSaveNameBuf.data()) : mEditPath.stem().string();
    auto resolvedHint = [&](const std::string& rawId) {
        std::string resolved = ITextureAtlasAsset::resolveMemberId(rawId, atlasStem);
        if (resolved != rawId) {
            ImGui::SameLine();
            ImGui::TextDisabled("-> %s", resolved.c_str());
        }
    };

    ImGui::Separator();
    ImGui::TextDisabled("Tiles (%d)", static_cast<int>(mTiles.size()));
    for (std::size_t i = 0; i < mTiles.size();) {
        ImGui::PushID(static_cast<int>(i));
        ImGui::Text("%s (%u,%u)", mTiles[i].id.c_str(), mTiles[i].col, mTiles[i].row);
        resolvedHint(mTiles[i].id);
        ImGui::SameLine();
        bool removed = ImGui::SmallButton("Remove");
        ImGui::PopID();
        if (removed)
            mTiles.erase(mTiles.begin() + static_cast<std::ptrdiff_t>(i));
        else
            ++i;
    }

    ImGui::Separator();
    ImGui::TextDisabled("Animation Lines (%d)", static_cast<int>(mLines.size()));
    for (std::size_t i = 0; i < mLines.size();) {
        ImGui::PushID(1000 + static_cast<int>(i));
        ImGui::Text("%s row %u [%u..%u]", mLines[i].id.c_str(), mLines[i].row, mLines[i].startCol,
                    mLines[i].startCol + mLines[i].frameCount - 1);
        resolvedHint(mLines[i].id);
        ImGui::SameLine();
        bool removed = ImGui::SmallButton("Remove");
        ImGui::PopID();
        if (removed)
            mLines.erase(mLines.begin() + static_cast<std::ptrdiff_t>(i));
        else
            ++i;
    }

    ImGui::Separator();
    bool editingInPlace = not mEditPath.empty();
    if (editingInPlace) {
        ImGui::TextDisabled("Editing %s", mEditPath.filename().string().c_str());
    } else {
        ImGui::SetNextItemWidth(-1.0f);
        ImGui::InputTextWithHint("##AtlasSaveName", "atlas name", mSaveNameBuf.data(), mSaveNameBuf.size());
    }

    bool canSave =
        mTileWidth > 0 && mTileHeight > 0 && not mTiles.empty() && (editingInPlace || mSaveNameBuf[0] != '\0');
    ImGui::BeginDisabled(not canSave);
    if (ImGui::Button(editingInPlace ? "Save" : "Save Atlas")) {
        std::filesystem::path path = mEditPath;
        if (path.empty()) {
            std::string name = mSaveNameBuf.data();
            path = mProjectDir / "atlases" / (name.ends_with(".xml") ? name : name + ".xml");
        }
        try {
            std::filesystem::create_directories(path.parent_path());

            AtlasManifestSpec spec;
            spec.imagePath = mImagePathForXml;
            spec.tileWidth = static_cast<uint32_t>(mTileWidth);
            spec.tileHeight = static_cast<uint32_t>(mTileHeight);
            spec.tiles = mTiles;
            spec.lines = mLines;
            ITextureAtlasAsset::writeNewFile(path, spec);

            auto atlas = mResourceManager->load<ITextureAtlasAsset>(path);
            if (editingInPlace) atlas->reload();
            mResourceManager->registerAtlasManifest(path);

            if (mOnSaved) mOnSaved();
            mOpen = false;
            ImGui::CloseCurrentPopup();
        } catch (const std::exception& e) {
            AELLO_LOG_WARNING("AtlasEditorPanel", "Failed to save atlas {}: {}", path.string(), e.what());
        }
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Cancel")) {
        mOpen = false;
        ImGui::CloseCurrentPopup();
    }
}

void AtlasEditorPanel::draw() {
    if (mOpenRequested) {
        ImGui::OpenPopup("Atlas Editor");
        mOpenRequested = false;
    }
    if (not mOpen) return;

    ImGui::SetNextWindowSize(ImVec2(1000.0f, 680.0f), ImGuiCond_Appearing);
    bool stayOpen = true;
    if (ImGui::BeginPopupModal("Atlas Editor", &stayOpen)) {
        ImGui::BeginChild("AtlasCanvasRegion", ImVec2(700.0f, 0.0f), true);
        drawCanvas();
        ImGui::EndChild();

        ImGui::SameLine();

        ImGui::BeginChild("AtlasSidebarRegion", ImVec2(0.0f, 0.0f), true);
        drawSidebar();
        ImGui::EndChild();

        ImGui::EndPopup();
    }
    if (not stayOpen) mOpen = false;
}

} // namespace Aello::Edit
