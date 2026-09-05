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

/// @brief The subdirs whose files become `<prefix><stem>` catalog ids
inline constexpr std::array<AssetDir, 9> ceAssetDirs{{
    {"materials", "material.", ".xml"},
    {"textures", "texture.", ".png .jpg .jpeg .ktx2"},
    {"atlases", "atlas.", ".xml"},
    {"models", "mesh.", ".obj .xml"},
    {"entities", "entity.", ".xml"},
    {"fonts", "font.", ".ttf .otf"},
    {"audio", "sound.", ".wav .mp3 .ogg"},
    {"shaders", "shader.", ".hlsl .vert .frag .geom .comp .glsl"},
    {"scripts", "script.", ".csproj .cs"},
}};

/// @brief Project-relative paths of the assets AelloEdit generates itself via
///        Add Primitive
/// @note The Resource browser hides these unless "Show defaults" is on.
///       Boilerplate shader copies are matched separately, by content.
inline constexpr std::array<std::string_view, 4> ceEditorDefaultAssetPaths{
    {"models/plane.obj", "models/cube.obj", "models/sphere.obj", "materials/primitive_lit.xml"}};

/// @brief Every subdir a fresh project is scaffolded with - ceAssetDirs plus the
///        ones with no id namespace of their own
/// @note "out" is an empty placeholder for later shipping/packaging stages -
///       nothing writes into it yet.
inline constexpr std::array<std::string_view, 11> ceScaffoldDirs{{"materials", "textures", "atlases", "models",
                                                                  "entities", "fonts", "audio", "worlds", "shaders",
                                                                  "scripts", "out"}};

/// @brief Split a space-separated extension string (an AssetDir::extensions) into
///        the vector ResourceManager::registerAssetDirectory expects
std::vector<std::string> splitExtensions(std::string_view spaceSeparated);

/// @brief The AssetDir whose subdir `file` sits directly under within
///        `projectDir`, or nullptr
const AssetDir* assetDirFor(const std::filesystem::path& file, const std::filesystem::path& projectDir);

/// @brief The friendly catalog id a picker should store for `file` - `<prefix><stem>`
///        if it's under a known ceAssetDirs subdir, otherwise its path relative
///        to `projectDir` (matching what ResourceManager::scanDirectory registered)
std::string friendlyAssetId(const std::filesystem::path& file, const std::filesystem::path& projectDir);

/// @brief The canonical, self-describing reference string a picker should write
///        to disk for `file`: "$<friendlyAssetId>" when `file` is under a known
///        ceAssetDirs subdir (so it resolves as a ResourceManager id), otherwise
///        "%<project-relative path>". See Aello::AssetId::fromString /
///        toCanonicalString.
std::string canonicalAssetRef(const std::filesystem::path& file, const std::filesystem::path& projectDir);

} // namespace Aello::Edit::ProjectLayout
