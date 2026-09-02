/**
 * @file TexturePickerModal.cpp
 * @author Shodan
 * @brief Implementation of TexturePickerModal
 * @version 0.1
 * @date 2026-08-30
 *
 * @copyright Copyright (c) 2026
 *
 */
#include "AelloEdit/Panels/TexturePickerModal.hpp"

#include "AelloEdit/PanelFilesystem.hpp"
#include "AelloEdit/ProjectLayout.hpp"

#include <Aello/Resource/AssetId.hpp>
#include <Aello/Resource/ResourceManager.hpp>

#include <imgui.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstring>
#include <vector>

namespace Aello::Edit::TexturePickerModal {

namespace {

struct PendingPicker {
    bool active = false;
    Aello::ResourceManager* resourceManager = nullptr;
    std::filesystem::path projectDir;
    Callback callback;
    std::array<char, 256> manualEntry{};
    bool openPopupRequested = false;
};

PendingPicker gPicker;

std::string lowerExtension(const std::filesystem::path& path) {
    std::string ext = path.extension().string();
    std::ranges::transform(ext, ext.begin(), [](unsigned char c) {
        return std::tolower(c);
    });
    return ext;
}

bool isTextureFile(const std::filesystem::path& path) {
    std::string ext = lowerExtension(path);
    return ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".ktx2";
}

bool isAtlasFile(const std::filesystem::path& path) {
    return lowerExtension(path) == ".xml";
}

void finish(const std::string& value, bool isId) {
    Callback callback = gPicker.callback;
    ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
    gPicker = PendingPicker{};
    if (callback) callback(value, isId);
}

} // namespace

void request(Aello::ResourceManager& resourceManager, const std::filesystem::path& projectDir,
             const std::string& currentValue, Callback callback) {
    gPicker = PendingPicker{};
    gPicker.active = true;
    gPicker.resourceManager = &resourceManager;
    gPicker.projectDir = projectDir;
    gPicker.callback = std::move(callback);

    std::size_t n = std::min(currentValue.size(), gPicker.manualEntry.size() - 1);
    std::memcpy(gPicker.manualEntry.data(), currentValue.data(), n);
    gPicker.manualEntry[n] = '\0';

    gPicker.openPopupRequested = true;
}

void draw() {
    if (not gPicker.active) return;

    const char* ceDialogId = "TexturePickerModal";
    if (gPicker.openPopupRequested) {
        ImGui::OpenPopup(ceDialogId);
        gPicker.openPopupRequested = false;
    }

    ImGui::SetNextWindowSize(ImVec2(460.0f, 460.0f), ImGuiCond_Appearing);
    if (not ImGui::BeginPopupModal(ceDialogId)) return;

    ImGui::TextUnformatted("Select a Texture, Atlas or asset ID");
    ImGui::SameLine();
    if (ImGui::SmallButton("Clear (flat)")) {
        finish("", false);
        return;
    }
    ImGui::Separator();

    ImGui::BeginChild("TexturePickerList", ImVec2(0.0f, 320.0f), true);

    std::vector<std::filesystem::path> textures = listFiles(gPicker.projectDir / "textures", isTextureFile);
    std::vector<std::filesystem::path> atlases = listFiles(gPicker.projectDir / "atlases", isAtlasFile);

    std::string pickedId;

    if (gPicker.resourceManager) {
        std::vector<CatalogEntry> catalog = gPicker.resourceManager->listCatalog();
        std::vector<const CatalogEntry*> subAssets;
        for (const CatalogEntry& entry : catalog) {
            if (entry.isSubAsset) subAssets.push_back(&entry);
        }
        std::ranges::sort(subAssets, [](const CatalogEntry* a, const CatalogEntry* b) {
            return a->id < b->id;
        });
        if (not subAssets.empty()) {
            ImGui::SeparatorText("atlas tiles / asset IDs");
            for (const CatalogEntry* entry : subAssets) {
                if (ImGui::Selectable(entry->id.c_str())) pickedId = entry->id;
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", entry->path.string().c_str());
            }
        }
    }

    if (not textures.empty()) {
        ImGui::SeparatorText("textures");
        for (const std::filesystem::path& file : textures) {
            if (ImGui::Selectable(file.filename().string().c_str()))
                pickedId = ProjectLayout::friendlyAssetId(file, gPicker.projectDir);
        }
    }
    if (not atlases.empty()) {
        ImGui::SeparatorText("atlases");
        for (const std::filesystem::path& file : atlases) {
            if (ImGui::Selectable(file.filename().string().c_str()))
                pickedId = ProjectLayout::friendlyAssetId(file, gPicker.projectDir);
        }
    }

    ImGui::EndChild();

    if (not pickedId.empty()) {
        finish(pickedId, true);
        return;
    }

    ImGui::Separator();
    ImGui::TextDisabled("Or type a path / asset id directly:");
    ImGui::InputText("##TextureManualEntry", gPicker.manualEntry.data(), gPicker.manualEntry.size());
    ImGui::SameLine();
    if (ImGui::Button("Use")) {
        std::string value = gPicker.manualEntry.data();
        if (not value.empty()) {
            // Strip any "$"/"%" the user typed - the material writer re-adds it
            // from the isId bit; MaterialData stores the bare value.
            Aello::AssetId ref = Aello::AssetId::fromString(value);
            finish(ref.isId() ? ref.getId() : ref.getPath().generic_string(), ref.isId());
            return;
        }
    }

    ImGui::Separator();
    if (ImGui::Button("Cancel")) {
        ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
        gPicker = PendingPicker{};
        return;
    }

    ImGui::EndPopup();
}

} // namespace Aello::Edit::TexturePickerModal
