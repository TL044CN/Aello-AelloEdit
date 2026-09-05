/**
 * @file MeshPickerModal.cpp
 * @author Shodan
 * @brief Implementation of MeshPickerModal
 * @version 0.1
 * @date 2026-08-31
 *
 * @copyright Copyright (c) 2026
 *
 */
#include "AelloEdit/Panels/MeshPickerModal.hpp"

#include "AelloEdit/ProjectLayout.hpp"

#include <Aello/Resource/AssetId.hpp>

#include <imgui.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <string>
#include <vector>

namespace Aello::Edit::MeshPickerModal {

namespace {

struct PendingPicker {
    bool active = false;
    std::filesystem::path modelsDir;
    Callback callback;
    std::array<char, 256> manualEntry{};
    bool openPopupRequested = false;
};

PendingPicker gPicker;

bool isMeshFile(const std::filesystem::path& path) {
    if (path.extension() == ".obj") return true;
    std::string name = path.filename().string();
    return name.ends_with(".mesh.xml");
}

} // namespace

void request(const std::filesystem::path& projectModelsDir, const std::string& currentValue, Callback callback) {
    gPicker = PendingPicker{};
    gPicker.active = true;
    gPicker.modelsDir = projectModelsDir;
    gPicker.callback = std::move(callback);

    std::size_t n = std::min(currentValue.size(), gPicker.manualEntry.size() - 1);
    std::memcpy(gPicker.manualEntry.data(), currentValue.data(), n);
    gPicker.manualEntry[n] = '\0';

    gPicker.openPopupRequested = true;
}

void draw() {
    if (not gPicker.active) return;

    const char* ceDialogId = "MeshPickerModal";
    if (gPicker.openPopupRequested) {
        ImGui::OpenPopup(ceDialogId);
        gPicker.openPopupRequested = false;
    }

    ImGui::SetNextWindowSize(ImVec2(420.0f, 380.0f), ImGuiCond_Appearing);
    if (not ImGui::BeginPopupModal(ceDialogId)) return;

    ImGui::TextUnformatted("Select a Mesh");
    ImGui::Separator();

    ImGui::BeginChild("MeshPickerList", ImVec2(0.0f, 260.0f), true);

    std::vector<std::filesystem::path> meshFiles;
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(gPicker.modelsDir, ec)) {
        if (ec) break;
        if (entry.is_regular_file() && isMeshFile(entry.path())) meshFiles.push_back(entry.path());
    }
    std::sort(meshFiles.begin(), meshFiles.end());

    std::filesystem::path picked;
    for (const std::filesystem::path& file : meshFiles) {
        if (ImGui::Selectable(file.filename().string().c_str())) picked = file;
    }

    ImGui::EndChild();

    if (not picked.empty()) {
        Callback callback = gPicker.callback;
        std::string ref = ProjectLayout::canonicalAssetRef(picked, gPicker.modelsDir.parent_path());
        ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
        gPicker = PendingPicker{};
        if (callback) callback(ref);
        return;
    }

    ImGui::Separator();
    ImGui::TextDisabled("Or type a path directly:");
    ImGui::InputText("##MeshManualEntry", gPicker.manualEntry.data(), gPicker.manualEntry.size());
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

} // namespace Aello::Edit::MeshPickerModal
