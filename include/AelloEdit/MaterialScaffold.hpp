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

/// @brief Generate `<projectDir>/shaders/<name>_{vert,frag}.hlsl` from the
///        starter templates, compile them, write `<projectDir>/materials/<name>.xml`
///        referencing the produced .spv, and load it into `resourceManager`
/// @details The shared implementation behind ResourceBrowserPanel's "New
///          Material" modal and SceneViewportLayer::addPrimitive(). A shader
///          that fails to compile is logged, not fatal - the material still
///          gets written and is editable afterwards.
/// @return The written material XML path
/// @throws Exceptions::AssetException if the material file itself can't be written
std::filesystem::path createStarterMaterial(const std::filesystem::path& projectDir, const std::string& name,
                                            ResourceManager& resourceManager);

} // namespace Aello::Edit
