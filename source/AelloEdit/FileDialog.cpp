#include "AelloEdit/FileDialog.hpp"

#include <imgui.h>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>

namespace Aello::Edit::FileDialog {

namespace {

enum class Mode { None, Directory, OpenFile, Text };

struct PendingDialog {
    Mode mode = Mode::None;
    std::string title;
    std::vector<std::string> filterPatterns; ///< Mode::OpenFile only

    std::filesystem::path currentDir;                  ///< Mode::Directory/OpenFile only
    std::optional<std::filesystem::path> selectedFile; ///< Mode::OpenFile only

    std::string promptLabel; ///< Mode::Text only
    std::array<char, 512> textBuf{};

    PathCallback pathCallback;
    TextCallback textCallback;

    bool openPopupRequested = false;
};

PendingDialog gPending;

std::filesystem::path startingDirectory() {
    if (const char* home = std::getenv("HOME")) return std::filesystem::path(home);
    return std::filesystem::current_path();
}

/// @brief Simple "*.ext" suffix matching - not full glob syntax, but every
///        filter pattern this project actually passes is shaped that way
bool matchesFilter(const std::filesystem::path& path, const std::vector<std::string>& patterns) {
    if (patterns.empty()) return true;

    std::string name = path.filename().string();
    for (const std::string& pattern : patterns) {
        if (not pattern.empty() && pattern.front() == '*') {
            std::string suffix = pattern.substr(1);
            if (name.size() >= suffix.size() && name.compare(name.size() - suffix.size(), suffix.size(), suffix) == 0) {
                return true;
            }
        } else if (name == pattern) {
            return true;
        }
    }
    return false;
}

void resetPending() {
    gPending = PendingDialog{};
}

/// @brief Fire whatever callback is pending (if any) with std::nullopt, then
///        clear all pending state - called before overwriting a still-open
///        dialog with a new request
void cancelPendingIfAny() {
    if (gPending.mode == Mode::None) return;
    if (gPending.mode == Mode::Text) {
        TextCallback callback = std::move(gPending.textCallback);
        resetPending();
        if (callback) callback(std::nullopt);
    } else {
        PathCallback callback = std::move(gPending.pathCallback);
        resetPending();
        if (callback) callback(std::nullopt);
    }
}

void finishWithPath(std::optional<std::filesystem::path> result) {
    PathCallback callback = std::move(gPending.pathCallback);
    resetPending();
    if (callback) callback(std::move(result));
}

void finishWithText(std::optional<std::string> result) {
    TextCallback callback = std::move(gPending.textCallback);
    resetPending();
    if (callback) callback(std::move(result));
}

} // namespace

void requestPickDirectory(const std::string& title, PathCallback callback) {
    cancelPendingIfAny();
    gPending.mode = Mode::Directory;
    gPending.title = title;
    gPending.currentDir = startingDirectory();
    gPending.pathCallback = std::move(callback);
    gPending.openPopupRequested = true;
}

void requestPickOpenFile(const std::string& title, const std::vector<std::string>& filterPatterns,
                         PathCallback callback) {
    cancelPendingIfAny();
    gPending.mode = Mode::OpenFile;
    gPending.title = title;
    gPending.filterPatterns = filterPatterns;
    gPending.currentDir = startingDirectory();
    gPending.pathCallback = std::move(callback);
    gPending.openPopupRequested = true;
}

void requestPromptText(const std::string& title, const std::string& prompt, const std::string& defaultText,
                       TextCallback callback) {
    cancelPendingIfAny();
    gPending.mode = Mode::Text;
    gPending.title = title;
    gPending.promptLabel = prompt;
    std::size_t n = std::min(defaultText.size(), gPending.textBuf.size() - 1);
    std::memcpy(gPending.textBuf.data(), defaultText.data(), n);
    gPending.textBuf[n] = '\0';
    gPending.textCallback = std::move(callback);
    gPending.openPopupRequested = true;
}

void draw() {
    if (gPending.mode == Mode::None) return;

    const char* dialogId = "FileDialog";
    if (gPending.openPopupRequested) {
        ImGui::OpenPopup(dialogId);
        gPending.openPopupRequested = false;
    }

    bool isTextMode = gPending.mode == Mode::Text;
    ImGui::SetNextWindowSize(ImVec2(560.0f, isTextMode ? 0.0f : 460.0f), ImGuiCond_Appearing);
    ImGuiWindowFlags flags = isTextMode ? ImGuiWindowFlags_AlwaysAutoResize : ImGuiWindowFlags_None;
    if (not ImGui::BeginPopupModal(dialogId, nullptr, flags)) return;

    ImGui::TextUnformatted(gPending.title.c_str());
    ImGui::Separator();

    if (isTextMode) {
        ImGui::TextUnformatted(gPending.promptLabel.c_str());
        if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
        ImGui::SetNextItemWidth(-1.0f);
        bool confirmed = ImGui::InputText("##TextEntry", gPending.textBuf.data(), gPending.textBuf.size(),
                                          ImGuiInputTextFlags_EnterReturnsTrue);

        if (ImGui::Button("OK") || confirmed) {
            std::string text = gPending.textBuf.data();
            ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
            finishWithText(text.empty() ? std::nullopt : std::optional<std::string>(std::move(text)));
            return;
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) {
            ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
            finishWithText(std::nullopt);
            return;
        }
        ImGui::EndPopup();
        return;
    }

    ImGui::TextUnformatted(gPending.currentDir.string().c_str());
    if (ImGui::Button("Up")) {
        std::filesystem::path parent = gPending.currentDir.parent_path();
        if (not parent.empty() && parent != gPending.currentDir) gPending.currentDir = parent;
    }
    ImGui::SameLine();
    if (ImGui::Button("Home")) gPending.currentDir = startingDirectory();

    ImGui::Separator();
    ImGui::BeginChild("FileBrowserList", ImVec2(0.0f, 300.0f), true);

    std::vector<std::filesystem::path> dirs;
    std::vector<std::filesystem::path> files;
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(gPending.currentDir, ec)) {
        if (ec) break;
        std::string name = entry.path().filename().string();
        if (name.empty() || name.front() == '.') continue;
        if (entry.is_directory()) {
            dirs.push_back(entry.path());
        } else if (gPending.mode == Mode::OpenFile && matchesFilter(entry.path(), gPending.filterPatterns)) {
            files.push_back(entry.path());
        }
    }
    std::sort(dirs.begin(), dirs.end());
    std::sort(files.begin(), files.end());

    for (const std::filesystem::path& dir : dirs) {
        std::string label = "[Dir] " + dir.filename().string();
        if (ImGui::Selectable(label.c_str())) {
            gPending.currentDir = dir;
            gPending.selectedFile.reset();
        }
    }
    for (const std::filesystem::path& file : files) {
        bool isSelected = gPending.selectedFile == file;
        if (ImGui::Selectable(file.filename().string().c_str(), isSelected)) gPending.selectedFile = file;
    }

    ImGui::EndChild();
    ImGui::Separator();

    if (gPending.mode == Mode::Directory) {
        if (ImGui::Button("Select This Folder")) {
            std::filesystem::path chosen = gPending.currentDir;
            ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
            finishWithPath(chosen);
            return;
        }
    } else {
        ImGui::BeginDisabled(not gPending.selectedFile.has_value());
        if (ImGui::Button("Open")) {
            std::filesystem::path chosen = *gPending.selectedFile;
            ImGui::EndDisabled();
            ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
            finishWithPath(chosen);
            return;
        }
        ImGui::EndDisabled();
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancel")) {
        ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
        finishWithPath(std::nullopt);
        return;
    }

    ImGui::EndPopup();
}

} // namespace Aello::Edit::FileDialog
