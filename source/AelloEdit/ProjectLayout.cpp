/**
 * @file ProjectLayout.cpp
 * @author Shodan
 * @brief Implementation of ProjectLayout
 * @version 0.1
 * @date 2026-09-01
 *
 * @copyright Copyright (c) 2026
 *
 */
#include "AelloEdit/ProjectLayout.hpp"

#include <Aello/Resource/AssetId.hpp>
#include <Aello/Resource/ResourceManager.hpp>

#include <sstream>

namespace Aello::Edit::ProjectLayout {

std::vector<std::string> splitExtensions(std::string_view spaceSeparated) {
    std::vector<std::string> out;
    std::istringstream stream{std::string(spaceSeparated)};
    std::string token;
    while (stream >> token)
        out.push_back(std::move(token));
    return out;
}

const AssetDir* assetDirFor(const std::filesystem::path& file, const std::filesystem::path& projectDir) {
    std::error_code ec;
    std::filesystem::path relative = std::filesystem::relative(file, projectDir, ec);
    if (ec || relative.empty()) return nullptr;

    std::string firstComponent = relative.begin()->string();
    for (const AssetDir& dir : ceAssetDirs) {
        if (firstComponent == dir.subdir) return &dir;
    }
    return nullptr;
}

std::string friendlyAssetId(const std::filesystem::path& file, const std::filesystem::path& projectDir) {
    if (const AssetDir* dir = assetDirFor(file, projectDir)) {
        return std::string(dir->idPrefix) + Aello::ResourceManager::friendlyStem(file);
    }
    std::error_code ec;
    std::filesystem::path relative = std::filesystem::relative(file, projectDir, ec);
    return (ec || relative.empty()) ? file.string() : relative.generic_string();
}

std::string canonicalAssetRef(const std::filesystem::path& file, const std::filesystem::path& projectDir) {
    if (assetDirFor(file, projectDir)) {
        return std::string(1, Aello::AssetId::ceIdPrefix) + friendlyAssetId(file, projectDir);
    }
    std::error_code ec;
    std::filesystem::path relative = std::filesystem::relative(file, projectDir, ec);
    std::string path = (ec || relative.empty()) ? file.generic_string() : relative.generic_string();
    return std::string(1, Aello::AssetId::cePathPrefix) + path;
}

} // namespace Aello::Edit::ProjectLayout
