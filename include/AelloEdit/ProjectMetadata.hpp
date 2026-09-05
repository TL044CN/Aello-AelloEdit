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

/// @brief A project's `<name>.aello.xml` content
/// @ingroup cpp_api
struct ProjectMetadata {
    std::string name;
    std::string createdUtc;    ///< ISO-8601, e.g. "2026-09-04T21:40:00Z"
    std::string lastOpenedUtc; ///< ISO-8601, updated every ProjectMetadataIO::ensureAndTouch() call
    int formatVersion = 1;
};

/// @brief Read/write ProjectMetadata's `<name>.aello.xml` file
namespace ProjectMetadataIO {

/// @brief The `*.aello.xml` file directly under `projectDir`, if one exists
/// @param projectDir The project root to look in
/// @return The file's path, or nullopt if none is present
std::optional<std::filesystem::path> find(const std::filesystem::path& projectDir);

/// @brief Ensure `projectDir` has a metadata file, bump its lastOpenedUtc to
///        now, and return the result
/// @details An existing file is read and re-saved with an updated
///          lastOpenedUtc; a malformed one is treated the same as a missing
///          one rather than blocking the project from opening. A missing file
///          is created fresh, named after `projectDir`'s own folder name.
/// @param projectDir The project root being opened
/// @return The now-current metadata (already written back to disk)
ProjectMetadata ensureAndTouch(const std::filesystem::path& projectDir);

} // namespace ProjectMetadataIO

} // namespace Aello::Edit
