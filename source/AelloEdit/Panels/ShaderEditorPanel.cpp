#include "AelloEdit/Panels/ShaderEditorPanel.hpp"

#include "AelloEdit/ShaderCompiler.hpp"
#include "AelloEdit/ShaderTemplates.hpp"

#include <Aello/Core/Logger.hpp>
#include <Aello/Renderer/IRenderer.hpp>

#include <imgui.h>

#include <algorithm>
#include <cctype>
#include <fstream>

namespace Aello::Edit {

void ShaderEditorPanel::loadSourceInto(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    std::string content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());

    constexpr std::size_t ceSlack = 8192;
    mSourceBuffer.assign(content.begin(), content.end());
    mSourceBuffer.resize(content.size() + ceSlack, '\0');

    mSourcePath = path;
    mCompileLog.clear();
    mCompileOk = false;
    mDirty = false;
}

void ShaderEditorPanel::openShaderSource(const std::filesystem::path& path) {
    loadSourceInto(path);
    mCompiledOutputPath = path;
    mCompiledOutputPath.replace_extension(".spv");
}

void ShaderEditorPanel::openFromCompiledPath(const std::filesystem::path& spvPath) {
    static const char* ceCandidateExtensions[] = {".hlsl", ".vert", ".frag", ".geom", ".comp", ".glsl"};
    std::filesystem::path shadersDir = mProjectDir / "shaders";
    std::string stem = spvPath.stem().string();

    for (const char* ext : ceCandidateExtensions) {
        std::filesystem::path candidate = shadersDir / (stem + ext);
        if (std::filesystem::exists(candidate)) {
            loadSourceInto(candidate);
            mCompiledOutputPath = spvPath;
            return;
        }
    }

    // Nothing found at all - create it, rather than leaving the editor empty
    // for a material that references a shader path with no source anywhere.
    std::string lowerStem = stem;
    std::transform(lowerStem.begin(), lowerStem.end(), lowerStem.begin(), [](unsigned char c) {
        return std::tolower(c);
    });
    bool looksLikeFragment = lowerStem.find("frag") != std::string::npos;

    std::filesystem::path sourcePath = shadersDir / (stem + ".hlsl");
    std::filesystem::create_directories(shadersDir);
    std::ofstream out(sourcePath, std::ios::binary | std::ios::trunc);
    out << (looksLikeFragment ? ShaderTemplates::ceStarterFragmentShader : ShaderTemplates::ceStarterVertexShader);
    out.close();

    AELLO_LOG_WARNING("ShaderEditorPanel", "No shader source found for {} - created a starter {} shader at {}",
                      spvPath.string(), looksLikeFragment ? "fragment" : "vertex", sourcePath.string());

    loadSourceInto(sourcePath);
    mCompiledOutputPath = spvPath;
}

void ShaderEditorPanel::compile(IRenderer& renderer) {
    if (mSourcePath.empty()) return;

    std::ofstream out(mSourcePath, std::ios::binary | std::ios::trunc);
    out << mSourceBuffer.data();
    out.close();
    mDirty = false;

    ShaderCompiler::Result result = ShaderCompiler::compile(mSourcePath, mCompiledOutputPath);
    mCompileOk = result.success;
    mCompileLog = result.log;

    if (result.success) renderer.invalidateShader(AssetId{mCompiledOutputPath});
}

void ShaderEditorPanel::drawContent(IRenderer& renderer) {
    if (mSourcePath.empty()) {
        ImGui::TextDisabled("No shader open.");
        return;
    }

    ImGui::TextUnformatted(mSourcePath.string().c_str());
    ImGui::SameLine();
    ImGui::TextDisabled("-> %s", mCompiledOutputPath.string().c_str());

    if (ImGui::Button("Compile")) compile(renderer);
    if (mDirty) {
        ImGui::SameLine();
        ImGui::TextDisabled("(unsaved edits)");
    }

    ImVec2 avail = ImGui::GetContentRegionAvail();
    float editorHeight = avail.y * 0.65f;
    if (ImGui::InputTextMultiline("##ShaderSource", mSourceBuffer.data(), mSourceBuffer.size(),
                                  ImVec2(-1.0f, editorHeight), ImGuiInputTextFlags_AllowTabInput)) {
        mDirty = true;
    }

    ImGui::Separator();
    ImGui::BeginChild("CompileLog", ImVec2(0.0f, 0.0f), true);
    ImGui::TextUnformatted(mCompileLog.empty() ? "(not compiled yet)" : mCompileLog.c_str());
    ImGui::EndChild();
}

} // namespace Aello::Edit
