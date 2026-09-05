/**
 * @file AudioPickerModal.cpp
 * @author Shodan
 * @brief Implementation of AudioPickerModal
 * @version 0.1
 * @date 2026-09-05
 *
 * @copyright Copyright (c) 2026
 *
 */
#include "AelloEdit/Panels/AudioPickerModal.hpp"

#include "AelloEdit/ProjectLayout.hpp"

#include <Aello/Resource/AssetId.hpp>

#include <imgui.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <vector>

namespace Aello::Edit::AudioPickerModal {

namespace {

struct PendingPicker {
    bool active = false;
    std::filesystem::path audioDir;
    Callback callback;
    std::array<char, 256> manualEntry{};
    bool openPopupRequested = false;
};

PendingPicker gPicker;

bool isAudioFile(const std::filesystem::path& path) {
    std::string ext = path.extension().string();
    return ext == ".wav" || ext == ".mp3" || ext == ".ogg";
}

} // namespace

void request(const std::filesystem::path& projectAudioDir, const std::string& currentValue, Callback callback) {
    gPicker = PendingPicker{};
    gPicker.active = true;
    gPicker.audioDir = projectAudioDir;
    gPicker.callback = std::move(callback);

    std::size_t n = std::min(currentValue.size(), gPicker.manualEntry.size() - 1);
    std::memcpy(gPicker.manualEntry.data(), currentValue.data(), n);
    gPicker.manualEntry[n] = '\0';

    gPicker.openPopupRequested = true;
}

void draw() {
    if (not gPicker.active) return;

    constexpr const char* ceDialogId = "AudioPickerModal";
    if (gPicker.openPopupRequested) {
        ImGui::OpenPopup(ceDialogId);
        gPicker.openPopupRequested = false;
    }

    ImGui::SetNextWindowSize(ImVec2(420.0f, 380.0f), ImGuiCond_Appearing);
    if (not ImGui::BeginPopupModal(ceDialogId)) return;

    ImGui::TextUnformatted("Select a Sound");
    ImGui::Separator();

    ImGui::BeginChild("AudioPickerList", ImVec2(0.0f, 260.0f), true);

    std::vector<std::filesystem::path> audioFiles;
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(gPicker.audioDir, ec)) {
        if (ec) break;
        if (entry.is_regular_file() && isAudioFile(entry.path())) audioFiles.push_back(entry.path());
    }
    std::sort(audioFiles.begin(), audioFiles.end());

    std::filesystem::path picked;
    for (const std::filesystem::path& file : audioFiles) {
        if (ImGui::Selectable(file.filename().string().c_str())) picked = file;
    }

    ImGui::EndChild();

    if (not picked.empty()) {
        Callback callback = gPicker.callback;
        std::string ref = ProjectLayout::canonicalAssetRef(picked, gPicker.audioDir.parent_path());
        ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
        gPicker = PendingPicker{};
        if (callback) callback(ref);
        return;
    }

    ImGui::Separator();
    ImGui::TextDisabled("Or type a path/asset ID directly:");
    ImGui::InputText("##AudioManualEntry", gPicker.manualEntry.data(), gPicker.manualEntry.size());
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

} // namespace Aello::Edit::AudioPickerModal
