/**
 * @file CodeEditorPanel.cpp
 * @author Shodan
 * @brief Multi document syntax highlighting code editor for the project's
 *        HLSL shaders and C# scripts, docked as a tab beside the Viewport
 * @version 0.1
 * @date 2026-09-04
 *
 * @copyright Copyright (c) 2026
 *
 */
#include "AelloEdit/Panels/CodeEditorPanel.hpp"

#include "AelloEdit/ShaderCompiler.hpp"
#include "AelloEdit/ShaderTemplates.hpp"

#include <Aello/Core/Logger.hpp>
#include <Aello/Renderer/IRenderer.hpp>
#include <Aello/Resource/AssetId.hpp>

#include <imgui.h>

#include <algorithm>
#include <cctype>
#include <fstream>
#include <iterator>
#include <system_error>

namespace Aello::Edit {

namespace {

std::string readFileText(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
}

void writeFileText(const std::filesystem::path& path, const std::string& text) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out << text;
}

/// @brief path's current on-disk mtime, or a default-constructed (epoch)
///        file_time_type if it can't be stat'd
std::filesystem::file_time_type diskWriteTimeOf(const std::filesystem::path& path) {
    std::error_code ec;
    std::filesystem::file_time_type time = std::filesystem::last_write_time(path, ec);
    return ec ? std::filesystem::file_time_type{} : time;
}

std::string lowerExtension(const std::filesystem::path& path) {
    std::string ext = path.extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return ext;
}

/// @brief A C# language definition for ImGuiColorTextEdit, which ships none
/// @note Same lexical grammar as its C++ one, with the C# keyword set.
const TextEditor::LanguageDefinition& cSharpLanguageDefinition() {
    static bool inited = false;
    static TextEditor::LanguageDefinition langDef;
    if (inited) return langDef;

    static const char* const cKeywords[] = {
        "abstract", "as",         "async",     "await",    "base",      "bool",     "break",   "byte",     "case",
        "catch",    "char",       "checked",   "class",    "const",     "continue", "decimal", "default",  "delegate",
        "do",       "double",     "else",      "enum",     "event",     "explicit", "extern",  "false",    "finally",
        "fixed",    "float",      "for",       "foreach",  "get",       "goto",     "if",      "implicit", "in",
        "init",     "int",        "interface", "internal", "is",        "lock",     "long",    "nameof",   "namespace",
        "new",      "null",       "object",    "operator", "out",       "override", "params",  "private",  "protected",
        "public",   "readonly",   "record",    "ref",      "return",    "sbyte",    "sealed",  "set",      "short",
        "sizeof",   "stackalloc", "static",    "string",   "struct",    "switch",   "this",    "throw",    "true",
        "try",      "typeof",     "uint",      "ulong",    "unchecked", "unsafe",   "ushort",  "using",    "var",
        "virtual",  "void",       "volatile",  "when",     "where",     "while",    "yield"};
    for (const char* k : cKeywords)
        langDef.mKeywords.insert(k);

    static const char* const cIdentifiers[] = {"Script",  "Entity",  "Transform",  "TransformRef", "RigidBodyRef",
                                               "Vector2", "Vector3", "Quaternion", "MathF",        "Math",
                                               "Input",   "Key",     "Log",        "Console",      "System"};
    for (const char* k : cIdentifiers) {
        TextEditor::Identifier id;
        id.mDeclaration = "Aello scripting API";
        langDef.mIdentifiers.insert(std::make_pair(std::string(k), id));
    }

    langDef.mTokenRegexStrings.push_back(std::make_pair<std::string, TextEditor::PaletteIndex>(
        "[ \\t]*#[ \\t]*[a-zA-Z_]+", TextEditor::PaletteIndex::Preprocessor));
    langDef.mTokenRegexStrings.push_back(std::make_pair<std::string, TextEditor::PaletteIndex>(
        "@?\\\"(\\\\.|[^\\\"])*\\\"", TextEditor::PaletteIndex::String));
    langDef.mTokenRegexStrings.push_back(std::make_pair<std::string, TextEditor::PaletteIndex>(
        "\\'\\\\?[^\\']\\'", TextEditor::PaletteIndex::CharLiteral));
    langDef.mTokenRegexStrings.push_back(std::make_pair<std::string, TextEditor::PaletteIndex>(
        "[+-]?([0-9]+([.][0-9]*)?|[.][0-9]+)([eE][+-]?[0-9]+)?[fFdDmM]?", TextEditor::PaletteIndex::Number));
    langDef.mTokenRegexStrings.push_back(std::make_pair<std::string, TextEditor::PaletteIndex>(
        "[+-]?[0-9]+[Uu]?[lL]?[lL]?", TextEditor::PaletteIndex::Number));
    langDef.mTokenRegexStrings.push_back(std::make_pair<std::string, TextEditor::PaletteIndex>(
        "0[xX][0-9a-fA-F]+[uU]?[lL]?[lL]?", TextEditor::PaletteIndex::Number));
    langDef.mTokenRegexStrings.push_back(std::make_pair<std::string, TextEditor::PaletteIndex>(
        "[a-zA-Z_][a-zA-Z0-9_]*", TextEditor::PaletteIndex::Identifier));
    langDef.mTokenRegexStrings.push_back(std::make_pair<std::string, TextEditor::PaletteIndex>(
        "[\\[\\]\\{\\}\\!\\%\\^\\&\\*\\(\\)\\-\\+\\=\\~\\|\\<\\>\\?\\/\\;\\,\\.]",
        TextEditor::PaletteIndex::Punctuation));

    langDef.mCommentStart = "/*";
    langDef.mCommentEnd = "*/";
    langDef.mSingleLineComment = "//";
    langDef.mCaseSensitive = true;
    langDef.mAutoIndentation = true;
    langDef.mName = "C#";

    inited = true;
    return langDef;
}

} // namespace

void CodeEditorPanel::configureEditor(Document& document) {
    document.editor.SetPalette(TextEditor::GetDarkPalette());
    document.editor.SetShowWhitespaces(false);
    document.editor.SetTabSize(4);

    switch (document.kind) {
    case Kind::Shader:
        document.editor.SetLanguageDefinition(TextEditor::LanguageDefinition::HLSL());
        break;
    case Kind::Script:
        document.editor.SetLanguageDefinition(cSharpLanguageDefinition());
        break;
    case Kind::Project:
        document.editor.SetLanguageDefinition(TextEditor::LanguageDefinition());
        break;
    }
}

CodeEditorPanel::Document* CodeEditorPanel::find(const std::filesystem::path& path) {
    for (std::unique_ptr<Document>& document : mDocuments) {
        if (document->path == path) return document.get();
    }
    return nullptr;
}

void CodeEditorPanel::openDocument(const std::filesystem::path& path, Kind kind) {
    if (Document* existing = find(path)) {
        mFocusRequest = existing;
        return;
    }

    auto document = std::make_unique<Document>();
    document->path = path;
    document->kind = kind;
    configureEditor(*document);
    document->editor.SetText(readFileText(path));
    document->diskWriteTime = diskWriteTimeOf(path);

    mFocusRequest = document.get();
    mDocuments.push_back(std::move(document));
}

void CodeEditorPanel::openShader(const std::filesystem::path& sourcePath) {
    openDocument(sourcePath, Kind::Shader);
    Document* document = find(sourcePath);
    document->compiledOutput = sourcePath;
    document->compiledOutput.replace_extension(".spv");
}

void CodeEditorPanel::openShaderFromCompiledPath(const std::filesystem::path& spvPath) {
    static const char* const cCandidateExtensions[] = {".hlsl", ".vert", ".frag", ".geom", ".comp", ".glsl"};
    std::filesystem::path shadersDir = mProjectDir / "shaders";
    std::string stem = spvPath.stem().string();

    for (const char* ext : cCandidateExtensions) {
        std::filesystem::path candidate = shadersDir / (stem + ext);
        if (std::filesystem::exists(candidate)) {
            openShader(candidate);
            find(candidate)->compiledOutput = spvPath;
            return;
        }
    }

    std::string lowerStem = stem;
    std::transform(lowerStem.begin(), lowerStem.end(), lowerStem.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    bool looksLikeFragment = lowerStem.find("frag") != std::string::npos;

    std::filesystem::path sourcePath = shadersDir / (stem + ".hlsl");
    std::filesystem::create_directories(shadersDir);
    std::ofstream out(sourcePath, std::ios::binary | std::ios::trunc);
    out << (looksLikeFragment ? ShaderTemplates::ceStarterFragmentShader : ShaderTemplates::ceStarterVertexShader);
    out.close();

    AELLO_LOG_WARNING("CodeEditorPanel", "No shader source found for {} - created a starter {} shader at {}",
                      spvPath.string(), looksLikeFragment ? "fragment" : "vertex", sourcePath.string());

    openShader(sourcePath);
    find(sourcePath)->compiledOutput = spvPath;
}

void CodeEditorPanel::openScript(const std::filesystem::path& path) {
    openDocument(path, lowerExtension(path) == ".csproj" ? Kind::Project : Kind::Script);
}

void CodeEditorPanel::save(Document& document) {
    writeFileText(document.path, document.editor.GetText());
    document.dirty = false;
    document.diskWriteTime = diskWriteTimeOf(document.path);
}

void CodeEditorPanel::build(Document& document, IRenderer& renderer) {
    save(document);

    if (document.kind == Kind::Shader) {
        ShaderCompiler::Result result = ShaderCompiler::compile(document.path, document.compiledOutput);
        document.buildOk = result.success;
        document.buildLog = result.log;
        if (result.success) renderer.invalidateShader(AssetId{document.compiledOutput});
        return;
    }

    if (mOnScriptBuildRequested) {
        CodeBuildResult result = mOnScriptBuildRequested(document.path);
        document.buildOk = result.ok;
        document.buildLog = result.log;
    }
}

void CodeEditorPanel::drawDocument(Document& document, IRenderer& renderer) {
    ImGui::TextDisabled("%s", document.path.string().c_str());

    ImGui::SameLine();
    if (ImGui::SmallButton("Save")) save(document);

    bool canBuild = document.kind == Kind::Shader || (document.kind == Kind::Script && mOnScriptBuildRequested);
    if (canBuild) {
        ImGui::SameLine();
        if (ImGui::SmallButton(document.kind == Kind::Shader ? "Compile" : "Build")) build(document, renderer);
    }
    if (document.kind == Kind::Shader) {
        ImGui::SameLine();
        ImGui::TextDisabled("-> %s", document.compiledOutput.filename().string().c_str());
    }
    if (document.dirty) {
        ImGui::SameLine();
        ImGui::TextDisabled("(unsaved)");
    }

    if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) &&
        ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_S))
        save(document);

    ImVec2 avail = ImGui::GetContentRegionAvail();
    document.editor.Render("##code", ImVec2(0.0f, avail.y * 0.72f), true);
    if (document.editor.IsTextChanged()) document.dirty = true;

    ImGui::Separator();
    ImGui::BeginChild("buildlog", ImVec2(0.0f, 0.0f), true);
    ImGui::TextUnformatted(document.buildLog.empty() ? "(not built yet)" : document.buildLog.c_str());
    ImGui::EndChild();
}

void CodeEditorPanel::draw(IRenderer& renderer) {
    ImGui::Begin("Code Editor");

    if (mDocuments.empty()) {
        ImGui::TextDisabled("No file open - pick a shader or script in Resources.");
        ImGui::End();
        return;
    }

    checkForExternalChanges();

    if (ImGui::BeginTabBar("CodeEditorTabs", ImGuiTabBarFlags_Reorderable | ImGuiTabBarFlags_AutoSelectNewTabs)) {
        for (std::unique_ptr<Document>& document : mDocuments) {
            ImGuiTabItemFlags flags = document->dirty ? ImGuiTabItemFlags_UnsavedDocument : 0;
            if (document.get() == mFocusRequest) flags |= ImGuiTabItemFlags_SetSelected;

            std::string label = document->path.filename().string() + "###" + document->path.string();
            if (ImGui::BeginTabItem(label.c_str(), &document->open, flags)) {
                drawDocument(*document, renderer);
                ImGui::EndTabItem();
            }

            // Closing a dirty tab needs confirmation; keep it open until answered.
            if (not document->open && document->dirty && mPendingClose != document.get()) {
                document->open = true;
                mPendingClose = document.get();
                ImGui::OpenPopup("Discard changes?");
            }
        }
        mFocusRequest = nullptr;
        ImGui::EndTabBar();
    }

    drawPendingCloseModal();
    drawPendingExternalChangeModal();

    std::erase_if(mDocuments, [](const std::unique_ptr<Document>& document) {
        return not document->open;
    });

    ImGui::End();
}

void CodeEditorPanel::drawPendingCloseModal() {
    if (not mPendingClose) return;

    ImGui::SetNextWindowSize(ImVec2(360.0f, 0.0f), ImGuiCond_Appearing);
    if (not ImGui::BeginPopupModal("Discard changes?", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;

    ImGui::TextWrapped("%s has unsaved changes.", mPendingClose->path.filename().string().c_str());
    if (ImGui::Button("Save")) {
        save(*mPendingClose);
        mPendingClose->open = false;
        mPendingClose = nullptr;
        ImGui::CloseCurrentPopup();
    }
    ImGui::SameLine();
    if (ImGui::Button("Discard")) {
        mPendingClose->open = false;
        mPendingClose = nullptr;
        ImGui::CloseCurrentPopup();
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancel")) {
        mPendingClose = nullptr; // tab stays open, still dirty
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

void CodeEditorPanel::checkForExternalChanges() {
    double now = ImGui::GetTime();
    if (mLastExternalCheckTime >= 0.0 && now - mLastExternalCheckTime < 1.0) return;
    mLastExternalCheckTime = now;

    for (std::unique_ptr<Document>& document : mDocuments) {
        if (document.get() == mPendingExternalChange) continue; // already awaiting an answer

        std::filesystem::file_time_type diskTime = diskWriteTimeOf(document->path);
        if (diskTime == document->diskWriteTime) continue;

        if (not document->dirty) {
            document->editor.SetText(readFileText(document->path));
            document->diskWriteTime = diskTime;
        } else if (not mPendingExternalChange) {
            mPendingExternalChange = document.get();
            ImGui::OpenPopup("File changed on disk");
        }
    }
}

void CodeEditorPanel::drawPendingExternalChangeModal() {
    if (not mPendingExternalChange) return;
    Document& document = *mPendingExternalChange;

    ImGui::SetNextWindowSize(ImVec2(420.0f, 0.0f), ImGuiCond_Appearing);
    if (not ImGui::BeginPopupModal("File changed on disk", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;

    ImGui::TextWrapped("%s changed on disk (edited outside AelloEdit?), and this tab has unsaved changes.",
                       document.path.filename().string().c_str());
    if (ImGui::Button("Reload from disk (discard my changes)")) {
        document.editor.SetText(readFileText(document.path));
        document.diskWriteTime = diskWriteTimeOf(document.path);
        document.dirty = false;
        mPendingExternalChange = nullptr;
        ImGui::CloseCurrentPopup();
    }
    ImGui::SameLine();
    if (ImGui::Button("Keep mine")) {
        // Don't reload, just adopt the disk mtime so this doesn't re-prompt
        // every check until the file changes again.
        document.diskWriteTime = diskWriteTimeOf(document.path);
        mPendingExternalChange = nullptr;
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

} // namespace Aello::Edit
