/**
 * @file LogPanel.cpp
 * @author Shodan
 * @brief Implementation of LogPanel
 * @version 0.1
 * @date 2026-09-05
 *
 * @copyright Copyright (c) 2026
 *
 */
#include "AelloEdit/Panels/LogPanel.hpp"

#include <Aello/Core/Logger.hpp>

#include <imgui.h>

#include <format>
#include <string>
#include <vector>

namespace Aello::Edit {

namespace {

constexpr const char* ceLevelNames[] = {"Trace", "Debug", "Info", "Warning", "Error", "Critical"};

ImVec4 colorForLevel(LogLevel level) {
    switch (level) {
    case LogLevel::Trace:
        return ImVec4(0.55f, 0.55f, 0.55f, 1.0f);
    case LogLevel::Debug:
        return ImVec4(0.75f, 0.75f, 0.75f, 1.0f);
    case LogLevel::Info:
        return ImVec4(1.0f, 1.0f, 1.0f, 1.0f);
    case LogLevel::Warning:
        return ImVec4(1.0f, 0.8f, 0.2f, 1.0f);
    case LogLevel::Error:
        return ImVec4(1.0f, 0.35f, 0.35f, 1.0f);
    case LogLevel::Critical:
        return ImVec4(1.0f, 0.1f, 0.1f, 1.0f);
    }
    return ImVec4(1.0f, 1.0f, 1.0f, 1.0f);
}

} // namespace

void LogPanel::draw(bool& open) {
    if (not open) return;
    if (not ImGui::Begin("Log", &open)) {
        ImGui::End();
        return;
    }

    if (ImGui::Button("Clear")) mClearedBefore = std::chrono::system_clock::now();
    ImGui::SameLine();
    ImGui::Checkbox("Auto-scroll", &mAutoScroll);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(140.0f);
    ImGui::Combo("Min level", &mMinLevelFilter, ceLevelNames, IM_ARRAYSIZE(ceLevelNames));

    ImGui::Separator();
    ImGui::BeginChild("LogScroll", ImVec2(0.0f, 0.0f), false, ImGuiWindowFlags_HorizontalScrollbar);

    std::vector<LogEntry> entries = Logger::recentEntries();
    for (const LogEntry& entry : entries) {
        if (entry.timestamp <= mClearedBefore) continue;
        if (static_cast<int>(entry.level) < mMinLevelFilter) continue;

        auto milliseconds = std::chrono::floor<std::chrono::milliseconds>(entry.timestamp);
        std::string line = std::format("[{:%H:%M:%S}] [{}] [{}] {}", milliseconds, Logger::levelName(entry.level),
                                       entry.category, entry.message);

        ImGui::PushStyleColor(ImGuiCol_Text, colorForLevel(entry.level));
        ImGui::TextUnformatted(line.c_str());
        ImGui::PopStyleColor();
    }

    if (mAutoScroll && ImGui::GetScrollY() >= ImGui::GetScrollMaxY()) ImGui::SetScrollHereY(1.0f);

    ImGui::EndChild();
    ImGui::End();
}

} // namespace Aello::Edit
