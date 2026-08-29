#include "AelloEdit/ShaderCompiler.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <sys/wait.h>

#ifndef AELLO_EDIT_GLSLC_PATH
#define AELLO_EDIT_GLSLC_PATH ""
#endif
#ifndef AELLO_EDIT_DXC_PATH
#define AELLO_EDIT_DXC_PATH ""
#endif
#ifndef AELLO_EDIT_SHADER_INCLUDE_DIR
#define AELLO_EDIT_SHADER_INCLUDE_DIR ""
#endif

namespace Aello::Edit::ShaderCompiler {

namespace {

/// @brief Wrap `text` in single quotes for safe interpolation into a shell
///        command line
std::string shellQuote(const std::string& text) {
    std::string quoted = "'";
    for (char c : text) {
        if (c == '\'') {
            quoted += "'\\''";
        } else {
            quoted += c;
        }
    }
    quoted += "'";
    return quoted;
}

/// @brief Guess a shader's pipeline stage from its filename, mirroring
///        AelloEngine/CMakeFiles/shaders.cmake's own naming convention
std::string guessStage(const std::filesystem::path& path) {
    std::string ext = path.extension().string();
    if (ext == ".vert") return "vertex";
    if (ext == ".frag") return "fragment";
    if (ext == ".geom") return "geometry";
    if (ext == ".comp") return "compute";

    std::string name = path.stem().string();
    std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) {
        return std::tolower(c);
    });
    if (name.find("vert") != std::string::npos) return "vertex";
    if (name.find("frag") != std::string::npos) return "fragment";
    if (name.find("geom") != std::string::npos) return "geometry";
    if (name.find("comp") != std::string::npos) return "compute";
    return "fragment";
}

} // namespace

Result compile(const std::filesystem::path& sourcePath, const std::filesystem::path& outputSpvPath) {
    if (not outputSpvPath.parent_path().empty()) {
        std::filesystem::create_directories(outputSpvPath.parent_path());
    }

    std::string glslcPath = AELLO_EDIT_GLSLC_PATH;
    std::string dxcPath = AELLO_EDIT_DXC_PATH;
    std::string includeDir = AELLO_EDIT_SHADER_INCLUDE_DIR;

    std::ifstream sourceFile(sourcePath, std::ios::binary);
    std::stringstream sourceStream;
    sourceStream << sourceFile.rdbuf();
    std::string source = sourceStream.str();

    bool isHlsl = sourcePath.extension() == ".hlsl";
    bool needsBindlessShadowArrays = source.find("AELLO_LIGHTBUFFER_HAS_SHADOW_ARRAYS") != std::string::npos;
    std::string stage = guessStage(sourcePath);

    bool useDxc = (needsBindlessShadowArrays || glslcPath.empty()) && not dxcPath.empty();

    std::string command;
    if (useDxc) {
        std::string profile = stage == "vertex"     ? "vs_6_0"
                              : stage == "geometry" ? "gs_6_0"
                              : stage == "compute"  ? "cs_6_0"
                                                    : "ps_6_0";
        command = shellQuote(dxcPath) + " -spirv -T " + profile + " -fspv-target-env=vulkan1.2";
        if (not includeDir.empty()) command += " -I " + shellQuote(includeDir);
        command += " -Fo " + shellQuote(outputSpvPath.string()) + " " + shellQuote(sourcePath.string());
    } else if (not glslcPath.empty()) {
        std::string lang = isHlsl ? "hlsl" : "glsl";
        command = shellQuote(glslcPath) + " -x " + lang + " -fshader-stage=" + stage + " -fauto-combined-image-sampler";
        if (not includeDir.empty()) command += " -I " + shellQuote(includeDir);
        command += " -o " + shellQuote(outputSpvPath.string()) + " " + shellQuote(sourcePath.string());
    } else {
        return Result{false, "No shader compiler available (glslc/dxc weren't found at CMake configure time)."};
    }

    command += " 2>&1";

    FILE* pipe = popen(command.c_str(), "r");
    if (not pipe) return Result{false, "Failed to launch compiler process."};

    std::string output;
    char buffer[512];
    while (fgets(buffer, sizeof(buffer), pipe))
        output += buffer;
    int status = pclose(pipe);
    bool success = WIFEXITED(status) && WEXITSTATUS(status) == 0;

    return Result{success, (success ? "Compiled successfully.\n" : "Compile failed:\n") + output};
}

} // namespace Aello::Edit::ShaderCompiler
