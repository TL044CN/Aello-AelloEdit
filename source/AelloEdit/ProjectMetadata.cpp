/**
 * @file ProjectMetadata.cpp
 * @author Shodan
 * @brief Implementation of ProjectMetadataIO
 * @version 0.1
 * @date 2026-09-04
 *
 * @copyright Copyright (c) 2026
 *
 */
#include "AelloEdit/ProjectMetadata.hpp"

#include <Aello/Serialization/Xml.hpp>

#include <ctime>
#include <system_error>

namespace Aello::Edit::ProjectMetadataIO {

namespace {

std::string nowUtcIso8601() {
    std::time_t now = std::time(nullptr);
    std::tm utc{};
    gmtime_r(&now, &utc);
    char buffer[32];
    std::strftime(buffer, sizeof(buffer), "%Y-%m-%dT%H:%M:%SZ", &utc);
    return buffer;
}

ProjectMetadata readFile(const std::filesystem::path& path) {
    std::vector<char> bytes = Xml::readFileBytes(path);
    Xml::Document doc(bytes, path);

    ProjectMetadata metadata;
    metadata.name = Xml::attribute<std::string>(doc.root(), "name").value_or("");
    metadata.createdUtc = Xml::attribute<std::string>(doc.root(), "createdUtc").value_or("");
    metadata.lastOpenedUtc = Xml::attribute<std::string>(doc.root(), "lastOpenedUtc").value_or("");
    metadata.formatVersion = Xml::attribute<int>(doc.root(), "formatVersion").value_or(1);
    return metadata;
}

void writeFile(const std::filesystem::path& path, const ProjectMetadata& metadata) {
    Xml::writeDocument("AelloProject", path, [&](xmlNode& root) {
        Xml::setAttribute(root, "name", metadata.name);
        Xml::setAttribute(root, "createdUtc", metadata.createdUtc);
        Xml::setAttribute(root, "lastOpenedUtc", metadata.lastOpenedUtc);
        Xml::setAttribute(root, "formatVersion", std::to_string(metadata.formatVersion));
    });
}

} // namespace

std::optional<std::filesystem::path> find(const std::filesystem::path& projectDir) {
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(projectDir, ec)) {
        if (ec) break;
        if (not entry.is_regular_file() || entry.path().extension() != ".xml") continue;
        if (entry.path().stem().string().ends_with(".aello")) return entry.path();
    }
    return std::nullopt;
}

ProjectMetadata ensureAndTouch(const std::filesystem::path& projectDir) {
    std::optional<std::filesystem::path> existing = find(projectDir);

    ProjectMetadata metadata;
    std::filesystem::path path;

    if (existing) {
        path = *existing;
        try {
            metadata = readFile(path);
        } catch (const std::exception&) {
            metadata = ProjectMetadata{};
        }
    } else {
        path = projectDir / (projectDir.filename().string() + ".aello.xml");
    }

    if (metadata.name.empty()) metadata.name = projectDir.filename().string();
    if (metadata.createdUtc.empty()) metadata.createdUtc = nowUtcIso8601();
    metadata.lastOpenedUtc = nowUtcIso8601();

    writeFile(path, metadata);
    return metadata;
}

} // namespace Aello::Edit::ProjectMetadataIO
