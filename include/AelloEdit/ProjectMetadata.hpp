/**
 * @file ProjectMetadata.hpp
 * @author Shodan
 * @brief A project's persisted identity: name and creation/last-opened
 *        timestamps, read from and written to its own `<name>.aello.xml`
 * @version 0.1
 * @date 2026-09-04
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include <filesystem>
#include <optional>
#include <string>

namespace Aello::Edit {

/// @brief Project metadata: name and timestamps.
struct ProjectMetadata {
    std::string name;
    std::string createdUtc;    ///< ISO-8601 creation timestamp
    std::string lastOpenedUtc; ///< ISO-8601 last-opened timestamp
    int formatVersion = 1;
};

/// @brief Read/write project metadata files.
namespace ProjectMetadataIO {

/// @brief Find the project metadata file.
/// @param projectDir Project root directory
/// @return File path, or nullopt if not found.
std::optional<std::filesystem::path> find(const std::filesystem::path& projectDir);

/// @brief Load or create project metadata and update the timestamp.
/// @param projectDir Project root directory
/// @return Metadata with updated lastOpenedUtc, written to disk.
ProjectMetadata ensureAndTouch(const std::filesystem::path& projectDir);

} // namespace ProjectMetadataIO

} // namespace Aello::Edit
