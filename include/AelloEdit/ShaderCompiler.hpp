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

/// @brief Shader compile result.
struct Result {
    bool success = false;
    std::string log; ///< Compiler output or error message
};

/// @brief Compile a shader to SPIR-V.
/// @param sourcePath Source shader file. Language is determined by extension.
/// @param outputSpvPath Output SPIR-V path. Parent directories are created.
/// @return Compile result with success status and output log.
Result compile(const std::filesystem::path& sourcePath, const std::filesystem::path& outputSpvPath);

} // namespace Aello::Edit::ShaderCompiler
