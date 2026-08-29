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
/// @details Has no ImGui::Begin()/End() of its own - drawContent() draws
///          directly into whatever window is already open. ChromeLayer hosts
///          it inside the same "Inspector" window InspectorPanel/
///          MaterialEditorPanel share, switching between the three by what's
///          currently selected, rather than three permanently-docked tabs (see
///          ChromeLayer's own doc comment). Opened either directly
///          (openShaderSource(), e.g. from the Resources panel's Shaders tab,
///          which always knows the exact source path already) or via
///          openFromCompiledPath() - the latter is what a material's shader
///          field resolves to, since a material only ever declares a compiled
///          .spv path, never its source; it searches the open project's own
///          shaders/ directory for a same-stemmed source file, and - per this
///          class's own "create it if it's missing" requirement - writes a
///          fresh ShaderTemplates starter (guessing vertex vs fragment from
///          the .spv's own filename) if nothing is found at all.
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
    /// @brief Set the currently open project's directory - openFromCompiledPath()
    ///        searches (and, if nothing's found, creates in) its shaders/ subdirectory
    /// @param dir The open project's root directory
    void setProjectDirectory(const std::filesystem::path& dir) {
        mProjectDir = dir;
    }

    /// @brief Get whether a shader is currently open - ChromeLayer uses this to
    ///        decide whether Shader mode is even selectable
    bool hasShaderOpen() const {
        return not mSourcePath.empty();
    }

    /// @brief Open a shader source file directly for editing
    /// @param path The source file's path
    void openShaderSource(const std::filesystem::path& path);

    /// @brief Open the source file for a material-declared compiled .spv path
    ///        (e.g. "shaders/lit_vert.spv") - see this class's own doc comment
    /// @param spvPath The compiled .spv path as a material declares it
    void openFromCompiledPath(const std::filesystem::path& spvPath);

    /// @brief Recompile the current buffer's content: writes it back to
    ///        mSourcePath, calls ShaderCompiler::compile(), and on success
    ///        calls IRenderer::invalidateShader(mCompiledOutputPath)
    /// @param renderer Used for invalidateShader() on a successful compile
    void compile(IRenderer& renderer);

    /// @brief Draw this panel's content into the currently-open ImGui window -
    ///        call once per frame, only while ChromeLayer's left-panel mode is
    ///        Shader (see this class's own doc comment)
    /// @param renderer Passed through to compile()
    void drawContent(IRenderer& renderer);
};

} // namespace Aello::Edit
