/**
 * @file MaterialScaffold.hpp
 * @author Shodan
 * @brief Creates a self-contained starter material (its own compiled HLSL
 *        vertex/fragment pair + a <Material> XML) inside an open project
 * @version 0.1
 * @date 2026-09-01
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include <filesystem>
#include <string>

namespace Aello {

class ResourceManager;

} // namespace Aello

namespace Aello::Edit {

/// @brief Create a new starter material in the project.
/// @details Generates shader pair, compiles to SPIR-V, writes material XML,
///          and loads it into the resource manager. Shader compile failures
///          log but do not prevent material creation.
/// @param projectDir Project root directory
/// @param name Material name
/// @param resourceManager Loads the new material
/// @return Path to the written material XML file
/// @throws Exceptions::AssetException if the material file write fails
std::filesystem::path createStarterMaterial(const std::filesystem::path& projectDir, const std::string& name,
                                            ResourceManager& resourceManager);

} // namespace Aello::Edit
