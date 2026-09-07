/**
 * @file CodeEditorPanel.hpp
 * @author Shodan
 * @brief Multi-document code editor for HLSL shaders and C# scripts.
 * @version 0.1
 * @date 2026-09-04
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include <cstdint>

#include <TextEditor.h>

#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace Aello {

class IRenderer;

} // namespace Aello

namespace Aello::Edit {

/// @brief Outcome of a script project build
/// @note See CodeEditorPanel::setOnScriptBuildRequested().
/// @ingroup cpp_api
struct CodeBuildResult {
    bool ok = false;
    std::string log;
};

/// @brief Code editor with syntax highlighting for HLSL shaders and C# scripts.
/// @details Shader tabs have a Compile button; script tabs have a Build button.
/// @ingroup cpp_api
class CodeEditorPanel {
private:
    /// @brief What a document is; drives its language definition and its build action
    enum class Kind { Shader, Script, Project };

    /// @brief One open file
    struct Document {
        std::filesystem::path path;
        Kind kind = Kind::Shader;
        TextEditor editor;
        std::filesystem::path compiledOutput; ///< Shader only: where Compile writes the .spv
        std::string buildLog;
        bool buildOk = false;
        bool dirty = false;
        bool open = true; ///< Bound to the tab's close button
        /// File modification time as of last read or write.
        std::filesystem::file_time_type diskWriteTime{};
    };

    std::filesystem::path mProjectDir;
    std::vector<std::unique_ptr<Document>> mDocuments;
    const Document* mFocusRequest = nullptr;    ///< Tab to select next frame.
    Document* mPendingClose = nullptr;          ///< Dirty tab awaiting close confirmation.
    Document* mPendingExternalChange = nullptr; ///< Dirty tab awaiting reload confirmation.
    double mLastExternalCheckTime = -1.0;       ///< Time of last disk modification check.

    std::function<CodeBuildResult(std::filesystem::path)> mOnScriptBuildRequested;

    /// @brief Configure a freshly opened document's editor: palette, tab size,
    ///        and the language definition for its Kind
    /// @param document The document whose editor to configure
    void configureEditor(Document& document);

    /// @brief The already-open document for `path`
    /// @param path The file to look up
    /// @return The open document, or nullptr if `path` isn't open
    Document* find(const std::filesystem::path& path);

    /// @brief Open `path` as `kind`, wiring the right language definition
    /// @note A no-op beyond requesting focus if `path` is already open.
    /// @param path The file to open
    /// @param kind Shader, Script, or Project
    void openDocument(const std::filesystem::path& path, Kind kind);

    /// @brief Write a document's buffer back to its file and clear its dirty flag
    /// @param document The document to save
    void save(Document& document);

    /// @brief Run Compile (shaders) or Build (scripts) for a document
    /// @param document The document to build
    /// @param renderer Passed to IRenderer::invalidateShader() on a good compile
    void build(Document& document, IRenderer& renderer);

    /// @brief Draw one document's tab contents: toolbar, editor, build log
    /// @param document The document to draw
    /// @param renderer Passed through to build()
    void drawDocument(Document& document, IRenderer& renderer);

    /// @brief Draw the Save/Discard/Cancel modal for mPendingClose, if one is set
    void drawPendingCloseModal();

    /// @brief Check for external file modifications; clean tabs reload silently.
    void checkForExternalChanges();

    /// @brief Draw the Reload/Keep-mine modal for mPendingExternalChange, if one is set
    void drawPendingExternalChangeModal();

public:
    /// @brief Set the currently open project's root directory
    /// @param dir The open project's root
    void setProjectDirectory(const std::filesystem::path& dir) {
        mProjectDir = dir;
    }

    /// @brief Set the callback script tabs' Build button runs after saving.
    /// @note If unset, the Build button stays hidden.
    /// @param callback Receives the saved .cs or .csproj path; returns the build outcome.
    void setOnScriptBuildRequested(std::function<CodeBuildResult(std::filesystem::path)>&& callback) {
        mOnScriptBuildRequested = std::move(callback);
    }

    /// @brief Open a shader source file for editing with HLSL highlighting
    /// @param sourcePath The shader source file's path
    void openShader(const std::filesystem::path& sourcePath);

    /// @brief Open the source for a compiled .spv file declared in a material.
    /// @note Resolves `shaders/<stem>.{hlsl,vert,frag,geom,comp,glsl}`,
    ///       creating a starter from ShaderTemplates if none exists.
    /// @param spvPath The compiled .spv file path from the material.
    void openShaderFromCompiledPath(const std::filesystem::path& spvPath);

    /// @brief Open a C# script file with C# highlighting, or a .csproj as plain text
    /// @param path The .cs or .csproj file's path
    void openScript(const std::filesystem::path& path);

    /// @brief Get whether any document is open
    bool hasOpenDocuments() const {
        return not mDocuments.empty();
    }

    /// @brief Draw the "Code Editor" window
    /// @note Owns its own ImGui::Begin/End call pair.
    /// @param renderer Passed through to a shader tab's Compile action
    void draw(IRenderer& renderer);
};

} // namespace Aello::Edit
