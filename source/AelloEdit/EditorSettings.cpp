/**
 * @file EditorSettings.cpp
 * @author Shodan
 * @brief Implementation of EditorSettings
 * @version 0.1
 * @date 2026-09-05
 *
 * @copyright Copyright (c) 2026
 *
 */
#include "AelloEdit/EditorSettings.hpp"

#include <fstream>
#include <sstream>
#include <string>

namespace Aello::Edit {

namespace {

constexpr const char* ceSettingsFile = "aello_edit.ini";

} // namespace

void EditorSettings::load() {
    recentProjects.clear();

    std::ifstream in(ceSettingsFile);
    if (not in) return;

    std::string line;
    while (std::getline(in, line)) {
        std::size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = line.substr(0, eq);
        std::string value = line.substr(eq + 1);
        if (key == "showResourceDefaults")
            showResourceDefaults = (value == "1");
        else if (key == "recentProject")
            recentProjects.emplace_back(value);
    }
}

void EditorSettings::save() const {
    std::ofstream out(ceSettingsFile, std::ios::trunc);
    out << "showResourceDefaults=" << (showResourceDefaults ? "1" : "0") << "\n";
    for (const std::filesystem::path& dir : recentProjects) {
        auto canonicalDir = std::filesystem::weakly_canonical(dir);
        out << "recentProject=" << canonicalDir.string() << "\n";
    }
}

void EditorSettings::noteProjectOpened(const std::filesystem::path& dir) {
    auto canonicalDir = std::filesystem::weakly_canonical(dir);
    std::erase(recentProjects, canonicalDir);
    recentProjects.insert(recentProjects.begin(), canonicalDir);
    if (recentProjects.size() > ceMaxRecentProjects) recentProjects.resize(ceMaxRecentProjects);
    save();
}

} // namespace Aello::Edit
