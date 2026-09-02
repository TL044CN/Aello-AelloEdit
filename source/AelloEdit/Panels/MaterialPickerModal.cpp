/**
 * @file MaterialPickerModal.cpp
 * @author Shodan
 * @brief Implementation of MaterialPickerModal
 * @version 0.1
 * @date 2026-08-30
 *
 * @copyright Copyright (c) 2026
 *
 */
#include "AelloEdit/Panels/MaterialPickerModal.hpp"

#include "AelloEdit/ProjectLayout.hpp"

#include <Aello/Resource/AssetId.hpp>

#include <imgui.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <vector>

namespace Aello::Edit::MaterialPickerModal {

namespace {

struct PendingPicker {
    bool active = false;
    std::filesystem::path materialsDir;
    Callback callback;
    std::array<char, 256> manualEntry{};
    bool openPopupRequested = false;
};

PendingPicker gPicker;

bool isMaterialFile(const std::filesystem::path& path) {
    std::string ext = path.extension().string();
    return ext == ".xml" || ext == ".mtl";
}

} // namespace

void request(const std::filesystem::path& projectMaterialsDir, const std::string& currentValue, Callback callback) {
    gPicker = PendingPicker{};
    gPicker.active = true;
    gPicker.materialsDir = projectMaterialsDir;
    gPicker.callback = std::move(callback);

    std::size_t n = std::min(currentValue.size(), gPicker.manualEntry.size() - 1);
    std::memcpy(gPicker.manualEntry.data(), currentValue.data(), n);
    gPicker.manualEntry[n] = '\0';

    gPicker.openPopupRequested = true;
}

void draw() {
    if (not gPicker.active) return;

    const char* ceDialogId = "MaterialPickerModal";
    if (gPicker.openPopupRequested) {
        ImGui::OpenPopup(ceDialogId);
        gPicker.openPopupRequested = false;
    }

    ImGui::SetNextWindowSize(ImVec2(420.0f, 380.0f), ImGuiCond_Appearing);
    if (not ImGui::BeginPopupModal(ceDialogId)) return;

    ImGui::TextUnformatted("Select a Material");
    ImGui::Separator();

    ImGui::BeginChild("MaterialPickerList", ImVec2(0.0f, 260.0f), true);

    std::vector<std::filesystem::path> materialFiles;
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(gPicker.materialsDir, ec)) {
        if (ec) break;
        if (entry.is_regular_file() && isMaterialFile(entry.path())) materialFiles.push_back(entry.path());
    }
    std::sort(materialFiles.begin(), materialFiles.end());

    std::filesystem::path picked;
    for (const std::filesystem::path& file : materialFiles) {
        if (ImGui::Selectable(file.filename().string().c_str())) picked = file;
    }

    ImGui::EndChild();

    if (not picked.empty()) {
        Callback callback = gPicker.callback;
        std::string ref = ProjectLayout::canonicalAssetRef(picked, gPicker.materialsDir.parent_path());
        ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
        gPicker = PendingPicker{};
        if (callback) callback(ref);
        return;
    }

    ImGui::Separator();
    ImGui::TextDisabled("Or type a path/asset ID directly:");
    ImGui::InputText("##MaterialManualEntry", gPicker.manualEntry.data(), gPicker.manualEntry.size());
    ImGui::SameLine();
    if (ImGui::Button("Use")) {
        Callback callback = gPicker.callback;
        std::string value = gPicker.manualEntry.data();
        if (not value.empty() && not AssetId::hasReferencePrefix(value)) {
            value = AssetId::fromString(value).toCanonicalString();
        }
        ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
        gPicker = PendingPicker{};
        if (callback && not value.empty()) callback(value);
        return;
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

} // namespace Aello::Edit::MaterialPickerModal
