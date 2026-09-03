/**
 * @file ScenePanel.cpp
 * @author Shodan
 * @brief Dockable panel showing the current scene's entity hierarchy
 * @version 0.1
 * @date 2026-08-29
 *
 * @copyright Copyright (c) 2026
 *
 */
#include "AelloEdit/Panels/ScenePanel.hpp"

#include "AelloEdit/SceneViewportLayer.hpp"

#include <imgui.h>

#include <algorithm>
#include <cstring>
#include <string>

namespace {

void copyToBuffer(char* buffer, std::size_t size, const std::string& text) {
    std::size_t n = std::min(text.size(), size - 1);
    std::memcpy(buffer, text.data(), n);
    buffer[n] = '\0';
}

} // namespace

namespace Aello::Edit {

void ScenePanel::drawWorldSection() {
    WorldMetadata* meta = mScene->getWorldMetadata();
    if (not meta) return;

    if (not ImGui::IsAnyItemActive()) {
        copyToBuffer(mWorldNameBuf.data(), mWorldNameBuf.size(), meta->name);
        mConstantRows.clear();
        for (const auto& [key, value] : meta->constants) {
            std::array<char, 256> buffer{};
            copyToBuffer(buffer.data(), buffer.size(), value);
            mConstantRows.emplace_back(key, buffer);
        }
        std::sort(mConstantRows.begin(), mConstantRows.end(), [](const auto& a, const auto& b) {
            return a.first < b.first;
        });
    }

    if (not ImGui::CollapsingHeader("World", ImGuiTreeNodeFlags_DefaultOpen)) return;

    if (ImGui::InputText("Name", mWorldNameBuf.data(), mWorldNameBuf.size())) {
        meta->name = mWorldNameBuf.data();
        mScene->markSceneDirty();
    }
    if (ImGui::InputFloat3("Gravity", &meta->gravity.x)) mScene->markSceneDirty();

    ImGui::SeparatorText("Constants");
    for (auto& [key, buffer] : mConstantRows) {
        ImGui::PushID(key.c_str());
        ImGui::TextUnformatted(key.c_str());
        ImGui::SameLine(130.0f);
        ImGui::SetNextItemWidth(-40.0f);
        if (ImGui::InputText("##value", buffer.data(), buffer.size())) {
            meta->constants[key] = buffer.data();
            mScene->markSceneDirty();
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("-")) {
            meta->constants.erase(key);
            mScene->markSceneDirty();
        }
        ImGui::PopID();
    }

    ImGui::SetNextItemWidth(120.0f);
    ImGui::InputText("##newConstant", mNewConstantKeyBuf.data(), mNewConstantKeyBuf.size());
    ImGui::SameLine();
    bool hasKey = mNewConstantKeyBuf[0] != '\0';
    ImGui::BeginDisabled(not hasKey || meta->constants.count(mNewConstantKeyBuf.data()) != 0);
    if (ImGui::SmallButton("+ Add constant")) {
        meta->constants[mNewConstantKeyBuf.data()] = "";
        mNewConstantKeyBuf[0] = '\0';
        mScene->markSceneDirty();
    }
    ImGui::EndDisabled();

    ImGui::Separator();
}

void ScenePanel::draw() {
    ImGui::Begin("Scene");

    if (not mScene || not mScene->hasWorldOpen()) {
        ImGui::TextDisabled("No world open - File > Open World or Entity...");
        ImGui::End();
        return;
    }

    drawWorldSection();

    auto selected = mScene->getSelectedEntity();
    ImGui::BeginDisabled(not selected);
    if (ImGui::Button("Delete") && selected) mScene->deleteEntity(*selected);
    ImGui::EndDisabled();

    WorldEntityPlacement* placement = selected ? mScene->getPlacement(*selected) : nullptr;
    bool canConvert = placement && not placement->prefabPath;
    ImGui::SameLine();
    ImGui::BeginDisabled(not canConvert);
    if (ImGui::Button("To Prefab") && canConvert && mOnConvertToPrefab) mOnConvertToPrefab(*selected);
    ImGui::EndDisabled();

    ImGui::Separator();

    for (Entity entity : mScene->getEntities()) {
        std::string label = mScene->getEntityLabel(entity);
        bool isSelected = selected.has_value() && *selected == entity;
        WorldEntityPlacement* rowPlacement = mScene->getPlacement(entity);
        ImGui::PushID(static_cast<int>(entity.index));

        if (rowPlacement) {
            bool editorVisible = not rowPlacement->editorHidden;
            if (ImGui::Checkbox("##editorVisible", &editorVisible)) {
                rowPlacement->editorHidden = not editorVisible;
                mScene->markSceneDirty();
            }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Visible in the editor viewport");
            ImGui::SameLine();

            bool playVisible = not rowPlacement->playHidden;
            if (ImGui::Checkbox("##playVisible", &playVisible)) {
                rowPlacement->playHidden = not playVisible;
                mScene->markSceneDirty();
            }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Visible while Play is running");
            ImGui::SameLine();
        }

        if (ImGui::Selectable(label.c_str(), isSelected)) {
            mScene->select(entity);
            if (mOnEntitySelected) mOnEntitySelected();
        }
        ImGui::PopID();
    }

    ImGui::End();
}

} // namespace Aello::Edit
