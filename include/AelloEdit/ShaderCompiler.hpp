/**
 * @file ShaderCompiler.hpp
 * @author Shodan
 * @brief Shells out to glslc/dxc to compile one shader source file to SPIR-V
 * @version 0.1
 * @date 2026-08-29
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include <filesystem>
#include <string>

namespace Aello::Edit::ShaderCompiler {

/// @brief One compile attempt's outcome
/// @ingroup cpp_api
struct Result {
    bool success = false;
    std::string log; ///< Compiler stdout+stderr, or an explanatory message if
                     ///< no compiler was available to even try
};

/// @brief Compile `sourcePath` to `outputSpvPath`
/// @details Shared by CodeEditorPanel's own Compile button and
///          ResourceBrowserPanel's "New Material" starter-shader generation -
///          factored out so both call the exact same glslc/dxc invocation
///          logic rather than maintaining two copies. Mirrors
///          AelloEngine/CMakeFiles/shaders.cmake's own compiler-selection
///          logic (glslc preferred; a shader using Light.hlsli's bindless
///          Shadow2DMaps[]/ShadowCubeMaps[] arrays forces dxc, since glslc's
///          HLSL frontend silently miscompiles unsized resource arrays) since
///          a live editor tool can't re-run CMake's own build-time function.
///          Compiler paths are baked at CMake configure time (see
///          AelloEdit/CMakeLists.txt's `AELLO_EDIT_GLSLC_PATH`/
///          `AELLO_EDIT_DXC_PATH`/`AELLO_EDIT_SHADER_INCLUDE_DIR` compile
///          definitions), not resolved via runtime $PATH lookup.
/// @param sourcePath The shader source file to compile - language (HLSL vs
///                    GLSL) is taken from its extension (.hlsl vs everything
///                    else), stage guessed from its filename
/// @param outputSpvPath Where to write the compiled SPIR-V - parent
///                       directories are created if needed
Result compile(const std::filesystem::path& sourcePath, const std::filesystem::path& outputSpvPath);

} // namespace Aello::Edit::ShaderCompiler
