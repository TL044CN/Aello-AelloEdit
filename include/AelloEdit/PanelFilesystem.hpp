/**
 * @file PanelFilesystem.hpp
 * @author Shodan
 * @brief Small filesystem helpers shared by the editor's picker panels
 * @version 0.1
 * @date 2026-08-30
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include <algorithm>
#include <filesystem>
#include <functional>
#include <system_error>
#include <vector>

namespace Aello::Edit {

/// @brief Non-recursive, sorted list of the regular files directly in `dir`
///        that satisfy `predicate` - empty if `dir` doesn't exist
inline std::vector<std::filesystem::path>
listFiles(const std::filesystem::path& dir, const std::function<bool(const std::filesystem::path&)>& predicate) {
    std::vector<std::filesystem::path> files;
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
        if (ec) break;
        if (entry.is_regular_file() && predicate(entry.path())) files.push_back(entry.path());
    }
    std::sort(files.begin(), files.end());
    return files;
}

} // namespace Aello::Edit
