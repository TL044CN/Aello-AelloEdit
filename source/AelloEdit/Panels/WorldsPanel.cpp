#include "AelloEdit/Panels/WorldsPanel.hpp"

#include "AelloEdit/FileDialog.hpp"
#include "AelloEdit/PreviewIcons.hpp"

#include <Aello/Core/Logger.hpp>
#include <Aello/Resource/AssetId.hpp>
#include <Aello/Resource/ResourceManager.hpp>
#include <Aello/World/IWorldAsset.hpp>

#include <imgui.h>

#include <algorithm>
#include <cctype>
#include <optional>

namespace {

constexpr float ceCellSize = 64.0f;
constexpr float ceIconSize = 44.0f;

bool hasSuffix(const std::filesystem::path& path, const std::string& suffix) {
    std::string name = path.filename().string();
    if (name.size() < suffix.size()) return false;
    return std::equal(suffix.rbegin(), suffix.rend(), name.rbegin());
}

} // namespace

namespace Aello::Edit {

WorldsPanel::WorldsPanel(ResourceManager& resourceManager) : mResourceManager(resourceManager) {}

void WorldsPanel::setProjectDirectory(const std::filesystem::path& dir) {
    mProjectDir = dir;
    refresh();
}

void WorldsPanel::refresh() {
    discover();
}

void WorldsPanel::discover() {
    mLoadedRows.clear();
    mUnloadedRows.clear();
    if (mProjectDir.empty()) return;

    for (const auto& asset : mResourceManager.getLoaded<IWorldAsset>()) {
        mLoadedRows.push_back(Row{asset->getPath().filename().string(), asset->getPath()});
    }

    std::filesystem::path worldsDir = mProjectDir / "worlds";
    if (not std::filesystem::exists(worldsDir)) return;

    for (const auto& entry : std::filesystem::recursive_directory_iterator(worldsDir)) {
        if (not entry.is_regular_file() || not hasSuffix(entry.path(), ".world.xml")) continue;
        bool alreadyLoaded = std::any_of(mLoadedRows.begin(), mLoadedRows.end(), [&](const Row& row) {
            return row.caption == entry.path().filename().string();
        });
        if (alreadyLoaded) continue;
        mUnloadedRows.push_back(Row{entry.path().filename().string(), entry.path()});
    }
}

void WorldsPanel::draw() {
    ImGui::Begin("Worlds");

    if (mProjectDir.empty()) {
        ImGui::TextDisabled("No project folder open - File > Open Project Folder...");
        ImGui::End();
        return;
    }

    if (ImGui::SmallButton("+ New World")) {
        FileDialog::requestPromptText("New World", "Name:", "NewWorld", [this](std::optional<std::string> name) {
            if (not name) return;
            std::string filename = *name;
            if (not filename.ends_with(".world.xml")) filename += ".world.xml";
            std::filesystem::path path = mProjectDir / "worlds" / filename;
            try {
                std::filesystem::create_directories(path.parent_path());
                IWorldAsset::writeNewFile(path);
                mResourceManager.load<IWorldAsset>(path);
                refresh();
                if (mOnWorldSelected) mOnWorldSelected(path);
            } catch (const std::exception& e) {
                AELLO_LOG_WARNING("WorldsPanel", "Failed to create world {}: {}", path.string(), e.what());
            }
        });
    }
    ImGui::Separator();

    float availWidth = ImGui::GetContentRegionAvail().x;
    int columns = std::max(1, static_cast<int>(availWidth / ceCellSize));

    auto drawRow = [&](const Row& row, bool loaded, int& column) {
        ImGui::PushID(row.caption.c_str());
        ImGui::BeginGroup();

        ImVec2 iconMin = ImGui::GetCursorScreenPos();
        ImVec2 iconMax(iconMin.x + ceIconSize, iconMin.y + ceIconSize);
        // InvisibleButton (not Dummy) so the icon is right-clickable for the
        // Delete context menu - same pattern as ResourceBrowserPanel::drawRow().
        ImGui::InvisibleButton("##icon", ImVec2(ceIconSize, ceIconSize));
        drawGenericIcon(*ImGui::GetWindowDrawList(), iconMin, iconMax, IconKind::World);

        if (ImGui::BeginPopupContextItem("WorldRowContext")) {
            if (ImGui::MenuItem("Delete")) {
                if (mOnWorldDeleted) mOnWorldDeleted(row.path);
                if (loaded) mResourceManager.unload(AssetId{row.path});
                std::error_code ec;
                std::filesystem::remove(row.path, ec);
                if (ec) AELLO_LOG_WARNING("WorldsPanel", "Failed to delete {}: {}", row.path.string(), ec.message());
                refresh();
            }
            ImGui::EndPopup();
        }

        ImGui::PushTextWrapPos(ImGui::GetCursorPos().x + ceCellSize - 6.0f);
        ImGui::TextWrapped("%s", row.caption.c_str());
        ImGui::PopTextWrapPos();

        if (not loaded) {
            if (ImGui::SmallButton("Load")) {
                try {
                    mResourceManager.load<IWorldAsset>(row.path);
                    refresh();
                } catch (const std::exception& e) {
                    AELLO_LOG_WARNING("WorldsPanel", "Failed to load {}: {}", row.path.string(), e.what());
                }
            }
        }
        if (mOnWorldSelected && ImGui::SmallButton("Edit")) {
            mOnWorldSelected(row.path);
        }
        ImGui::EndGroup();
        ImGui::PopID();

        ++column;
        if (column < columns)
            ImGui::SameLine(0.0f, 8.0f);
        else
            column = 0;
    };

    // Both loops iterate a copy - a Load or Delete click's refresh() rebuilds
    // mLoadedRows/mUnloadedRows mid-iteration, and drawRow keeps touching its
    // `row` afterwards.
    ImGui::SeparatorText("Loaded");
    if (mLoadedRows.empty()) {
        ImGui::TextDisabled("(none loaded)");
    } else {
        int column = 0;
        std::vector<Row> loadedSnapshot = mLoadedRows;
        for (const Row& row : loadedSnapshot)
            drawRow(row, true, column);
        if (column != 0) ImGui::NewLine();
    }

    if (not mUnloadedRows.empty()) {
        ImGui::SeparatorText("Not loaded");
        int column = 0;
        std::vector<Row> unloadedSnapshot = mUnloadedRows;
        for (const Row& row : unloadedSnapshot)
            drawRow(row, false, column);
        if (column != 0) ImGui::NewLine();
    }

    ImGui::End();
}

} // namespace Aello::Edit
