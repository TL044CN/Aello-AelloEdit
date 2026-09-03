/**
 * @file MaterialScaffold.cpp
 * @author Shodan
 * @brief Implementation of createStarterMaterial
 * @version 0.1
 * @date 2026-09-01
 *
 * @copyright Copyright (c) 2026
 *
 */
#include "AelloEdit/MaterialScaffold.hpp"

#include "AelloEdit/ShaderCompiler.hpp"
#include "AelloEdit/ShaderTemplates.hpp"

#include <Aello/Core/Logger.hpp>
#include <Aello/Resource/IMaterialAsset.hpp>
#include <Aello/Resource/ResourceManager.hpp>

#include <fstream>

namespace Aello::Edit {

std::filesystem::path createStarterMaterial(const std::filesystem::path& projectDir, const std::string& name,
                                            ResourceManager& resourceManager) {
    std::filesystem::path materialPath = projectDir / "materials" / (name + ".xml");
    std::filesystem::create_directories(materialPath.parent_path());

    std::filesystem::path shadersDir = projectDir / "shaders";
    std::filesystem::create_directories(shadersDir);

    std::filesystem::path vertSource = shadersDir / (name + "_vert.hlsl");
    std::filesystem::path fragSource = shadersDir / (name + "_frag.hlsl");
    std::ofstream(vertSource, std::ios::binary | std::ios::trunc) << ShaderTemplates::ceStarterVertexShader;
    std::ofstream(fragSource, std::ios::binary | std::ios::trunc) << ShaderTemplates::ceStarterFragmentShader;

    std::filesystem::path vertSpv = vertSource;
    vertSpv.replace_extension(".spv");
    std::filesystem::path fragSpv = fragSource;
    fragSpv.replace_extension(".spv");

    ShaderCompiler::Result vertResult = ShaderCompiler::compile(vertSource, vertSpv);
    if (not vertResult.success)
        AELLO_LOG_WARNING("MaterialScaffold", "Starter vertex shader for {} failed to compile: {}", name,
                          vertResult.log);
    ShaderCompiler::Result fragResult = ShaderCompiler::compile(fragSource, fragSpv);
    if (not fragResult.success)
        AELLO_LOG_WARNING("MaterialScaffold", "Starter fragment shader for {} failed to compile: {}", name,
                          fragResult.log);

    MaterialData defaultData;
    defaultData.withVertexShader((std::filesystem::path("shaders") / vertSpv.filename()).generic_string())
        .withFragmentShader((std::filesystem::path("shaders") / fragSpv.filename()).generic_string())
        .withFrontFace(WindingOrder::CounterClockwise);
    IMaterialAsset::writeNewFile(materialPath, defaultData);
    resourceManager.load<IMaterialAsset>(materialPath);
    return materialPath;
}

} // namespace Aello::Edit
