#include "AelloEdit/Panels/ShaderPickerModal.hpp"

#include "AelloEdit/FileDialog.hpp"
#include "AelloEdit/ShaderCompiler.hpp"
#include "AelloEdit/ShaderTemplates.hpp"

#include <Aello/Core/Logger.hpp>

#include <imgui.h>

#include <algorithm>
#include <fstream>
#include <optional>
#include <vector>

namespace Aello::Edit::ShaderPickerModal {

namespace {

struct PendingPicker {
    bool active = false;
    std::filesystem::path shadersDir;
    Stage stage = Stage::Vertex;
    Callback callback;
    bool openPopupRequested = false;
};

PendingPicker gPicker;

bool isShaderSourceFile(const std::filesystem::path& path) {
    static const char* ceShaderExtensions[] = {".hlsl", ".vert", ".frag", ".geom", ".comp", ".glsl"};
    std::string ext = path.extension().string();
    for (const char* candidate : ceShaderExtensions) {
        if (ext == candidate) return true;
    }
    return false;
}

/// @brief Write `stage`'s starter template to `sourcePath`, compile it, and
///        return the resulting .spv path (logging a warning, not throwing, if
///        the compile itself fails - the caller still gets a usable path to
///        reference and fix later in the Shader Editor)
std::filesystem::path createStarterShader(const std::filesystem::path& sourcePath, Stage stage) {
    std::filesystem::create_directories(sourcePath.parent_path());
    std::ofstream out(sourcePath, std::ios::binary | std::ios::trunc);
    out << (stage == Stage::Vertex ? ShaderTemplates::ceStarterVertexShader : ShaderTemplates::ceStarterFragmentShader);
    out.close();

    std::filesystem::path spvPath = sourcePath;
    spvPath.replace_extension(".spv");
    ShaderCompiler::Result result = ShaderCompiler::compile(sourcePath, spvPath);
    if (not result.success) {
        AELLO_LOG_WARNING("ShaderPickerModal", "New shader {} failed to compile: {}", sourcePath.string(), result.log);
    }
    return spvPath;
}

} // namespace

void request(const std::filesystem::path& projectShadersDir, Stage stage, Callback callback) {
    gPicker = PendingPicker{};
    gPicker.active = true;
    gPicker.shadersDir = projectShadersDir;
    gPicker.stage = stage;
    gPicker.callback = std::move(callback);
    gPicker.openPopupRequested = true;
}

void draw() {
    if (not gPicker.active) return;

    const char* ceDialogId = "ShaderPickerModal";
    if (gPicker.openPopupRequested) {
        ImGui::OpenPopup(ceDialogId);
        gPicker.openPopupRequested = false;
    }

    ImGui::SetNextWindowSize(ImVec2(420.0f, 380.0f), ImGuiCond_Appearing);
    if (not ImGui::BeginPopupModal(ceDialogId)) return;

    ImGui::TextUnformatted(gPicker.stage == Stage::Vertex ? "Select a Vertex Shader" : "Select a Fragment Shader");
    ImGui::Separator();

    if (ImGui::Button("+ New Shader")) {
        std::filesystem::path shadersDir = gPicker.shadersDir;
        Stage stage = gPicker.stage;
        Callback callback = gPicker.callback;

        FileDialog::requestPromptText(
            "New Shader", "Name:", stage == Stage::Vertex ? "NewVertexShader" : "NewFragmentShader",
            [shadersDir, stage, callback](std::optional<std::string> name) {
                if (not name) return;
                std::string suffix = stage == Stage::Vertex ? "_vert.hlsl" : "_frag.hlsl";
                std::filesystem::path spvPath = createStarterShader(shadersDir / (*name + suffix), stage);
                if (callback) callback(spvPath);
            });

        ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
        gPicker = PendingPicker{};
        return;
    }

    ImGui::Separator();
    ImGui::BeginChild("ShaderPickerList", ImVec2(0.0f, 260.0f), true);

    std::vector<std::filesystem::path> shaderFiles;
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(gPicker.shadersDir, ec)) {
        if (ec) break;
        if (entry.is_regular_file() && isShaderSourceFile(entry.path())) shaderFiles.push_back(entry.path());
    }
    std::sort(shaderFiles.begin(), shaderFiles.end());

    std::optional<std::filesystem::path> pickedSource;
    for (const std::filesystem::path& file : shaderFiles) {
        if (ImGui::Selectable(file.filename().string().c_str())) pickedSource = file;
    }

    ImGui::EndChild();

    if (pickedSource) {
        std::filesystem::path spvPath = *pickedSource;
        spvPath.replace_extension(".spv");
        ShaderCompiler::Result result = ShaderCompiler::compile(*pickedSource, spvPath);
        if (not result.success) {
            AELLO_LOG_WARNING("ShaderPickerModal", "{} failed to compile: {}", pickedSource->string(), result.log);
        }

        Callback callback = gPicker.callback;
        ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
        gPicker = PendingPicker{};
        if (callback) callback(spvPath);
        return;
    }

    ImGui::Separator();
    if (ImGui::Button("Cancel")) {
        ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
        gPicker = PendingPicker{};
        return;
    }

    ImGui::EndPopup();
}

} // namespace Aello::Edit::ShaderPickerModal
