/**
 * @file ShaderEditorPanel.hpp
 * @author Shodan
 * @brief Editor over one shader source file, embedded in ChromeLayer's unified
 *        left-side property panel
 * @version 0.2
 * @date 2026-08-29
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace Aello {

class IRenderer;

} // namespace Aello

namespace Aello::Edit {

/// @brief Plain text editor over one HLSL/GLSL shader source file, with a
///        Compile button (ShaderCompiler::compile()) that writes fresh SPIR-V
///        and calls IRenderer::invalidateShader() so the next material
///        instantiate() picks it up.
class ShaderEditorPanel {
private:
    std::filesystem::path mProjectDir;

    std::filesystem::path mSourcePath;
    std::filesystem::path mCompiledOutputPath; ///< Where Compile writes the .spv - see class doc comment
    std::vector<char> mSourceBuffer;
    std::string mCompileLog;
    bool mCompileOk = false;
    bool mDirty = false;

    /// @brief Load `path`'s content into mSourceBuffer, resetting mCompileLog
    void loadSourceInto(const std::filesystem::path& path);

public:
    /// @brief Set the currently open project's directory
    /// @param dir The open project's root directory
    void setProjectDirectory(const std::filesystem::path& dir) {
        mProjectDir = dir;
    }

    /// @brief Get whether a shader is currently open
    bool hasShaderOpen() const {
        return not mSourcePath.empty();
    }

    /// @brief Open a shader source file directly for editing
    /// @param path The source file's path
    void openShaderSource(const std::filesystem::path& path);

    /// @brief Open the source file for a material-declared compiled .spv path
    ///        (e.g. "shaders/lit_vert.spv")
    /// @param spvPath The compiled .spv path as a material declares it
    void openFromCompiledPath(const std::filesystem::path& spvPath);

    /// @brief Recompile the current buffer's content: writes it back to
    ///        mSourcePath, calls ShaderCompiler::compile(), and on success
    ///        calls IRenderer::invalidateShader(mCompiledOutputPath)
    /// @param renderer Used for invalidateShader() on a successful compile
    void compile(IRenderer& renderer);

    /// @brief Draw this panel's content into the currently-open ImGui window
    /// @param renderer Passed through to compile()
    void drawContent(IRenderer& renderer);
};

} // namespace Aello::Edit
