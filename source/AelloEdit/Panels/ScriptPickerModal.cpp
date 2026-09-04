/**
 * @file ScriptPickerModal.cpp
 * @author Shodan
 * @brief Implementation of ScriptPickerModal
 * @version 0.1
 * @date 2026-09-05
 *
 * @copyright Copyright (c) 2026
 *
 */
#include "AelloEdit/Panels/ScriptPickerModal.hpp"

#include <imgui.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <vector>

namespace Aello::Edit::ScriptPickerModal {

namespace {

struct PendingPicker {
    bool active = false;
    std::filesystem::path scriptsDir;
    Callback callback;
    std::array<char, 256> manualEntry{};
    bool openPopupRequested = false;
};

PendingPicker gPicker;

bool isScriptFile(const std::filesystem::path& path) {
    return path.extension() == ".cs";
}

/// @brief Every `.cs` file under `dir`, skipping build output (bin/obj)
std::vector<std::filesystem::path> scriptFilesUnder(const std::filesystem::path& dir) {
    std::vector<std::filesystem::path> files;
    std::error_code ec;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(dir, ec)) {
        if (ec) break;
        if (not entry.is_regular_file() || not isScriptFile(entry.path())) continue;
        std::string path = entry.path().generic_string();
        if (path.find("/bin/") != std::string::npos || path.find("/obj/") != std::string::npos) continue;
        files.push_back(entry.path());
    }
    std::sort(files.begin(), files.end());
    return files;
}

} // namespace

void request(const std::filesystem::path& projectScriptsDir, const std::string& currentValue, Callback&& callback) {
    gPicker = PendingPicker{};
    gPicker.active = true;
    gPicker.scriptsDir = projectScriptsDir;
    gPicker.callback = std::move(callback);

    std::size_t n = std::min(currentValue.size(), gPicker.manualEntry.size() - 1);
    std::memcpy(gPicker.manualEntry.data(), currentValue.data(), n);
    gPicker.manualEntry[n] = '\0';

    gPicker.openPopupRequested = true;
}

void draw() {
    if (not gPicker.active) return;

    const char* ceDialogId = "ScriptPickerModal";
    if (gPicker.openPopupRequested) {
        ImGui::OpenPopup(ceDialogId);
        gPicker.openPopupRequested = false;
    }

    ImGui::SetNextWindowSize(ImVec2(420.0f, 380.0f), ImGuiCond_Appearing);
    if (not ImGui::BeginPopupModal(ceDialogId)) return;

    ImGui::TextUnformatted("Select a Script");
    ImGui::Separator();

    ImGui::BeginChild("ScriptPickerList", ImVec2(0.0f, 260.0f), true);

    std::string picked;
    for (const std::filesystem::path& file : scriptFilesUnder(gPicker.scriptsDir)) {
        std::string name = file.stem().string();
        if (ImGui::Selectable(name.c_str())) picked = name;
    }

    ImGui::EndChild();

    if (not picked.empty()) {
        Callback callback = gPicker.callback;
        ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
        gPicker = PendingPicker{};
        if (callback) callback(picked);
        return;
    }

    ImGui::Separator();
    ImGui::TextDisabled("Or type a behavior name directly:");
    ImGui::InputText("##ScriptManualEntry", gPicker.manualEntry.data(), gPicker.manualEntry.size());
    ImGui::SameLine();
    if (ImGui::Button("Use")) {
        Callback callback = gPicker.callback;
        std::string value = gPicker.manualEntry.data();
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

} // namespace Aello::Edit::ScriptPickerModal
