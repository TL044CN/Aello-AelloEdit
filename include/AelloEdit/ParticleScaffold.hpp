/**
 * @file ParticleScaffold.hpp
 * @author Shodan
 * @brief Creates a starter particle emitter file inside an open project
 * @version 0.1
 * @date 2026-12-06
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

/// @brief Creates particle_emitters/<name>.xml, loads it, and registers its asset id
/// @param projectDir Project root directory
/// @param name Emitter name, without an extension
/// @param textureRef Texture reference, "$id" or "%path"
/// @param resourceManager Loads the new emitter
/// @return Path of the new file
/// @throws Exceptions::AssetException if the file exists, or the file or the
///         texture is not usable
std::filesystem::path createStarterParticleEmitter(const std::filesystem::path& projectDir, const std::string& name,
                                                   const std::string& textureRef, ResourceManager& resourceManager);

} // namespace Aello::Edit
