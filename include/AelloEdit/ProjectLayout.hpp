/**
 * @file ProjectLayout.hpp
 * @author Shodan
 * @brief The conventional subdirectory layout of an AelloEdit project and the
 *        asset-id namespace each directory gets
 * @version 0.1
 * @date 2026-09-01
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include <array>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace Aello::Edit::ProjectLayout {

/// @brief One conventional project subdirectory and the friendly asset-id
///        namespace files under it are registered as (see
///        ResourceManager::registerAssetDirectory)
/// @ingroup cpp_api
struct AssetDir {
    std::string_view subdir;
    std::string_view idPrefix;
    std::string_view extensions; ///< space-separated, lowercase (e.g. ".png .jpg")
};

/// @brief Standard asset directories and their ID prefixes.
inline constexpr std::array<AssetDir, 10> ceAssetDirs{{
    {"materials", "material.", ".xml"},
    {"textures", "texture.", ".png .jpg .jpeg .ktx2"},
    {"atlases", "atlas.", ".xml"},
    {"models", "mesh.", ".obj .xml"},
    {"entities", "entity.", ".xml"},
    {"fonts", "font.", ".ttf .otf"},
    {"audio", "sound.", ".wav .mp3 .ogg"},
    {"shaders", "shader.", ".hlsl .vert .frag .geom .comp .glsl"},
    {"scripts", "script.", ".csproj .cs"},
    {"particle_emitters", "particles.", ".xml"},
}};

/// @brief Default asset paths created by Add Primitive.
inline constexpr std::array<std::string_view, 4> ceEditorDefaultAssetPaths{
    {"models/plane.obj", "models/cube.obj", "models/sphere.obj", "materials/primitive_lit.xml"}};

/// @brief All subdirectories in a new project.
inline constexpr std::array<std::string_view, 12> ceScaffoldDirs{{"materials", "textures", "atlases", "models",
                                                                  "entities", "fonts", "audio", "worlds", "shaders",
                                                                  "scripts", "particle_emitters", "out"}};

/// @brief Split a space-separated extension string.
std::vector<std::string> splitExtensions(std::string_view spaceSeparated);

/// @brief Find the AssetDir for a file, or nullptr.
const AssetDir* assetDirFor(const std::filesystem::path& file, const std::filesystem::path& projectDir);

/// @brief Get the friendly asset ID for a file.
std::string friendlyAssetId(const std::filesystem::path& file, const std::filesystem::path& projectDir);

/// @brief Get the canonical asset reference string for a file.
std::string canonicalAssetRef(const std::filesystem::path& file, const std::filesystem::path& projectDir);

} // namespace Aello::Edit::ProjectLayout
