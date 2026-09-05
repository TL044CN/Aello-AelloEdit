/**
 * @file CodeEditorPanel.hpp
 * @author Shodan
 * @brief Multi document syntax highlighting code editor for the project's
 *        HLSL shaders and C# scripts, docked as a tab beside the Viewport
 * @version 0.1
 * @date 2026-09-04
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

// <cstdint> must precede <TextEditor.h>: the vendored header uses uint8_t and
// uint64_t without including it itself, and would not compile as this
// header's first include.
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

/// @brief One "Code Editor" dock window with an internal tab bar over open
///        documents. Shader tabs get a Compile button
///        (ShaderCompiler::compile() + IRenderer::invalidateShader()); script
///        tabs get a Build button that runs the callback set via
///        setOnScriptBuildRequested(). Syntax highlighting is HLSL for shaders
///        and a hand-written C# definition for scripts (ImGuiColorTextEdit
///        ships no C# one).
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
        /// @brief path's on-disk mtime as of the last read/write this panel did -
        ///        see checkForExternalChanges()
        std::filesystem::file_time_type diskWriteTime{};
    };

    std::filesystem::path mProjectDir;
    std::vector<std::unique_ptr<Document>> mDocuments;
    const Document* mFocusRequest = nullptr;    ///< Tab to select on the next frame
    Document* mPendingClose = nullptr;          ///< A dirty tab awaiting its close confirmation
    Document* mPendingExternalChange = nullptr; ///< A dirty tab awaiting its reload-from-disk confirmation
    double mLastExternalCheckTime = -1.0;       ///< ImGui::GetTime() as of the last disk-mtime sweep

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

    /// @brief Sweep open documents (throttled to about once a second) for a
    ///        file whose on-disk mtime moved past what this panel last read/wrote
    /// @details A clean tab reloads silently. A dirty tab instead queues
    ///          mPendingExternalChange for drawPendingExternalChangeModal() -
    ///          same "don't clobber unsaved edits" reasoning as the close-tab
    ///          confirmation, just triggered by an external edit instead of a
    ///          close click.
    void checkForExternalChanges();

    /// @brief Draw the Reload/Keep-mine modal for mPendingExternalChange, if one is set
    void drawPendingExternalChangeModal();

public:
    /// @brief Set the currently open project's root directory
    /// @param dir The open project's root
    void setProjectDirectory(const std::filesystem::path& dir) {
        mProjectDir = dir;
    }

    /// @brief Set the callback a script tab's Build button runs after saving
    /// @note Its CodeBuildResult::log is shown in the build log pane. Left
    ///       unset (e.g. no CoreCLR backend), the Build button stays hidden.
    /// @param callback Takes the saved .cs or .csproj path, returns the build outcome
    void setOnScriptBuildRequested(std::function<CodeBuildResult(std::filesystem::path)>&& callback) {
        mOnScriptBuildRequested = std::move(callback);
    }

    /// @brief Open a shader source file for editing with HLSL highlighting
    /// @param sourcePath The shader source file's path
    void openShader(const std::filesystem::path& sourcePath);

    /// @brief Open the source for a material declared compiled .spv path
    /// @note Resolves `shaders/<stem>.{hlsl,vert,frag,geom,comp,glsl}`,
    ///       generating a starter from ShaderTemplates if none exists.
    /// @param spvPath The compiled .spv path as a material declares it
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
