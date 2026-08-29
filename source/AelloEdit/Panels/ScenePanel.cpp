#include "AelloEdit/Panels/ScenePanel.hpp"

#include "AelloEdit/SceneViewportLayer.hpp"

#include <imgui.h>

#include <string>

namespace Aello::Edit {

void ScenePanel::draw() {
    ImGui::Begin("Scene");

    if (not mScene || not mScene->hasWorldOpen()) {
        ImGui::TextDisabled("No world open - File > Open World or Entity...");
        ImGui::End();
        return;
    }

    if (ImGui::Button("New Entity")) {
        Entity entity = mScene->createEntity("Entity");
        mScene->select(entity);
        if (mOnEntitySelected) mOnEntitySelected();
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(not mScene->isDirty());
    if (ImGui::Button("Save")) mScene->save();
    ImGui::EndDisabled();

    auto selected = mScene->getSelectedEntity();
    ImGui::SameLine();
    ImGui::BeginDisabled(not selected || mScene->hasRenderable(*selected));
    if (ImGui::Button("Delete") && selected) mScene->deleteEntity(*selected);
    ImGui::EndDisabled();
    if (selected && mScene->hasRenderable(*selected) && ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Can't safely delete a renderable entity yet - known engine gap.");
    }

    ImGui::Separator();

    for (Entity entity : mScene->getEntities()) {
        std::string label = mScene->getEntityLabel(entity);
        bool isSelected = selected.has_value() && *selected == entity;
        ImGui::PushID(static_cast<int>(entity.index));
        if (ImGui::Selectable(label.c_str(), isSelected)) {
            mScene->select(entity);
            if (mOnEntitySelected) mOnEntitySelected();
        }
        ImGui::PopID();
    }

    ImGui::End();
}

} // namespace Aello::Edit
