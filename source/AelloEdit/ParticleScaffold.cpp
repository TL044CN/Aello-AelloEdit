/**
 * @file ParticleScaffold.cpp
 * @author Shodan
 * @brief Implementation of createStarterParticleEmitter()
 * @version 0.1
 * @date 2026-12-06
 *
 * @copyright Copyright (c) 2026
 *
 */
#include "AelloEdit/ParticleScaffold.hpp"

#include "AelloEdit/ProjectLayout.hpp"

#include <Aello/Core/Exceptions.hpp>
#include <Aello/Renderer/PipelineDesc.hpp>
#include <Aello/Resource/IParticleEmitterAsset.hpp>
#include <Aello/Resource/ResourceManager.hpp>

namespace Aello::Edit {

std::filesystem::path createStarterParticleEmitter(const std::filesystem::path& projectDir, const std::string& name,
                                                   const std::string& textureRef, ResourceManager& resourceManager) {
    std::filesystem::path path = projectDir / "particle_emitters" / (name + ".xml");
    if (std::filesystem::exists(path)) {
        throw Exceptions::AssetException("The file already exists: " + path.string());
    }
    std::filesystem::create_directories(path.parent_path());

    ParticleEmitterData data;
    data.emissionRate = 30.0f;
    data.maxParticles = 200;
    data.lifetimeMin = 0.8f;
    data.lifetimeMax = 1.5f;
    data.spawnVolumeMin = glm::vec3(-0.1f, 0.0f, -0.1f);
    data.spawnVolumeMax = glm::vec3(0.1f, 0.0f, 0.1f);
    data.velocityMin = glm::vec3(-0.3f, 0.8f, -0.3f);
    data.velocityMax = glm::vec3(0.3f, 1.6f, 0.3f);
    data.sizeStart = 0.2f;
    data.sizeEnd = 0.05f;
    data.colorStart = glm::vec4(1.0f, 0.7f, 0.2f, 1.0f);
    data.colorEnd = glm::vec4(1.0f, 0.1f, 0.0f, 0.0f);
    data.blendMode = BlendMode::Additive;
    data.texture = textureRef;

    IParticleEmitterAsset::writeNewFile(path, data);
    try {
        resourceManager.load<IParticleEmitterAsset>(path);
    } catch (const std::exception&) {
        std::filesystem::remove(path);
        throw;
    }
    resourceManager.registerAsset(ProjectLayout::friendlyAssetId(path, projectDir), path);
    return path;
}

} // namespace Aello::Edit
