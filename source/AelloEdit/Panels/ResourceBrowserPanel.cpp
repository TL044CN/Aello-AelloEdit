/**
 * @file ResourceBrowserPanel.cpp
 * @author Shodan
 * @brief Panel to open a project directory and browse its materials, textures,
 *        meshes, entities, fonts, sounds, and shaders
 * @version 0.2
 * @date 2026-08-29
 *
 * @copyright Copyright (c) 2026
 *
 */
#include "AelloEdit/Panels/ResourceBrowserPanel.hpp"

#include "AelloEdit/FileDialog.hpp"
#include "AelloEdit/MaterialScaffold.hpp"
#include "AelloEdit/ParticleScaffold.hpp"
#include "AelloEdit/ProjectLayout.hpp"
#include "AelloEdit/Panels/ShaderPickerModal.hpp"
#include "AelloEdit/ShaderCompiler.hpp"
#include "AelloEdit/ShaderTemplates.hpp"

#include <Aello/Core/Logger.hpp>
#include <Aello/ECS/Transform.hpp>
#include <Aello/Platform/Vulkan/VulkanTexture.hpp>
#include <Aello/Renderer/IPipeline.hpp>
#include <Aello/Renderer/IRenderer.hpp>
#include <Aello/Resource/IAudioAsset.hpp>
#include <Aello/Resource/IFontAsset.hpp>
#include <Aello/Resource/IMaterialAsset.hpp>
#include <Aello/Resource/IMeshAsset.hpp>
#include <Aello/Resource/IParticleEmitterAsset.hpp>
#include <Aello/Resource/ITextureAsset.hpp>
#include <Aello/Resource/ITextureAtlasAsset.hpp>
#include <Aello/Resource/ResourceManager.hpp>
#include <Aello/World/IEntityAsset.hpp>

#include <imgui.h>
#include <backends/imgui_impl_vulkan.h>

#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>
#include <optional>
#include <unordered_set>

namespace {

bool hasSuffix(const std::filesystem::path& path, const std::string& suffix) {
    std::string name = path.filename().string();
    if (name.size() < suffix.size()) return false;
    return std::equal(suffix.rbegin(), suffix.rend(), name.rbegin());
}

std::string lowerExtension(const std::filesystem::path& path) {
    std::string ext = path.extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) {
        return std::tolower(c);
    });
    return ext;
}

std::vector<std::filesystem::path> filesUnder(const std::filesystem::path& dir,
                                              const std::function<bool(const std::filesystem::path&)>& match) {
    std::vector<std::filesystem::path> results;
    if (not std::filesystem::exists(dir)) return results;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(dir)) {
        if (entry.is_regular_file() && match(entry.path())) results.push_back(entry.path());
    }
    return results;
}

template<typename AssetVector> std::unordered_set<std::string> loadedFilenames(const AssetVector& assets) {
    std::unordered_set<std::string> names;
    for (const auto& asset : assets)
        names.insert(asset->getPath().filename().string());
    return names;
}

} // namespace

namespace Aello::Edit {

ResourceBrowserPanel::ResourceBrowserPanel(ResourceManager& resourceManager, IRenderer& renderer)
    : mResourceManager(resourceManager), mRenderer(renderer) {}

void ResourceBrowserPanel::openProjectDirectory(const std::filesystem::path& dir) {
    mProjectDir = dir;
    mResourceManager.scanDirectory(dir);

    mResourceManager.setTextureCacheDirectory(dir / ".aello_cache" / "textures");
    mResourceManager.setHotReloadEnabled(true);

    refresh();
}

void ResourceBrowserPanel::refresh() {
    rebuildRows();
}

void ResourceBrowserPanel::registerAssetIds() {
    if (mProjectDir.empty()) return;
    for (const ProjectLayout::AssetDir& dir : ProjectLayout::ceAssetDirs) {
        mResourceManager.registerAssetDirectory(mProjectDir / dir.subdir, std::string(dir.idPrefix),
                                                ProjectLayout::splitExtensions(dir.extensions));
    }
}

std::string ResourceBrowserPanel::captionFor(const std::filesystem::path& file) const {
    if (auto id = mResourceManager.findIdForPath(file)) return *id;
    return ProjectLayout::friendlyAssetId(file, mProjectDir);
}

void ResourceBrowserPanel::rebuildRows() {
    registerAssetIds();

    struct Pending {
        std::string atlasKey;
        Row row;
    };

    Aello::GUI::DebugPreviewAtlas debugAtlas;
    auto iconPx = static_cast<uint32_t>(ceIconSize);

    std::vector<Pending> materialPending;
    for (const auto& material : mResourceManager.getLoaded<IMaterialAsset>()) {
        std::string key = "material:" + material->getPath().string();
        auto pixels = bakeLitSpherePixels(iconPx, glm::vec3(material->getAlbedo()), material->getRoughness(),
                                          material->getMetallic(), material->getEmissive());
        auto tex = std::make_shared<ITextureAsset>(iconPx, iconPx, ITexture::Format::RGBA8, std::move(pixels),
                                                   mResourceManager.getImageDecoders());
        debugAtlas.addSource(key, tex, glm::uvec2(iconPx, iconPx));
        materialPending.push_back(Pending{
            key, Row{captionFor(material->getPath()), IconKind::Material, true, true, {}, material->getPath()}});
    }

    std::vector<Pending> texturePending;
    for (const auto& texture : mResourceManager.getLoaded<ITextureAsset>()) {
        std::string key = "texture:" + texture->getPath().string();
        debugAtlas.addSource(key, texture, glm::uvec2(iconPx, iconPx));
        texturePending.push_back(
            Pending{key, Row{captionFor(texture->getPath()), IconKind::Texture, true, true, {}, texture->getPath()}});
    }

    std::vector<Pending> atlasPending;
    for (const auto& atlas : mResourceManager.getLoaded<ITextureAtlasAsset>()) {
        std::string key = "atlas:" + atlas->getPath().string();
        auto wholeCanvas =
            std::make_shared<ITextureAsset>(atlas->getWidth(), atlas->getHeight(), ITexture::Format::RGBA8,
                                            *atlas->getPixels(), mResourceManager.getImageDecoders());
        debugAtlas.addSource(key, wholeCanvas, glm::uvec2(iconPx, iconPx));
        atlasPending.push_back(
            Pending{key, Row{captionFor(atlas->getPath()), IconKind::Texture, true, true, {}, atlas->getPath()}});
    }

    std::vector<Pending> fontPending;
    for (const auto& font : mResourceManager.getLoaded<IFontAsset>()) {
        std::string key = "font:" + font->getPath().string();
        auto pixels = bakeFontGlyphPreviewPixels(*font->getAtlasData(), iconPx);
        auto tex = std::make_shared<ITextureAsset>(iconPx, iconPx, ITexture::Format::RGBA8, std::move(pixels),
                                                   mResourceManager.getImageDecoders());
        debugAtlas.addSource(key, tex, glm::uvec2(iconPx, iconPx));
        fontPending.push_back(
            Pending{key, Row{captionFor(font->getPath()), IconKind::Font, true, true, {}, font->getPath()}});
    }

    std::vector<Row> meshRows;
    for (const auto& mesh : mResourceManager.getLoaded<IMeshAsset>())
        meshRows.push_back(Row{captionFor(mesh->getPath()), IconKind::Mesh, true, false, {}, mesh->getPath()});

    std::vector<Row> entityRows;
    for (const auto& entity : mResourceManager.getLoaded<IEntityAsset>())
        entityRows.push_back(Row{captionFor(entity->getPath()), IconKind::Entity, true, false, {}, entity->getPath()});

    std::vector<Row> soundRows;
    for (const auto& audio : mResourceManager.getLoaded<IAudioAsset>())
        soundRows.push_back(Row{captionFor(audio->getPath()), IconKind::Sound, true, false, {}, audio->getPath()});

    std::vector<Row> particleRows;
    for (const auto& emitter : mResourceManager.getLoaded<IParticleEmitterAsset>()) {
        particleRows.push_back(
            Row{captionFor(emitter->getPath()), IconKind::Particle, true, false, {}, emitter->getPath()});
    }

    Aello::GUI::DebugPreviewAtlasHandle newHandle = debugAtlas.build(mRenderer);

    auto toRows = [&](std::vector<Pending> pending) {
        std::vector<Row> rows;
        rows.reserve(pending.size());
        for (auto& p : pending) {
            p.row.uv = debugAtlas.getRegion(p.atlasKey);
            rows.push_back(std::move(p.row));
        }
        return rows;
    };

    mMaterialRows = toRows(std::move(materialPending));
    mTextureRows = toRows(std::move(texturePending));
    mAtlasRows = toRows(std::move(atlasPending));
    mFontRows = toRows(std::move(fontPending));
    mMeshRows = std::move(meshRows);
    mEntityRows = std::move(entityRows);
    mSoundRows = std::move(soundRows);
    mParticleRows = std::move(particleRows);

    if (mAtlasTextureId != VK_NULL_HANDLE) {
        ImGui_ImplVulkan_RemoveTexture(mAtlasTextureId);
        mAtlasTextureId = VK_NULL_HANDLE;
    }
    mAtlasHandle = newHandle;

    if (mProjectDir.empty()) {
        mShaderRows.clear();
        mScriptRows.clear();
        return;
    }

    mShaderRows.clear();
    auto shaderMatch = [](const auto& p) {
        std::string ext = lowerExtension(p);
        return ext == ".hlsl" || ext == ".vert" || ext == ".frag" || ext == ".geom" || ext == ".comp" || ext == ".glsl";
    };
    for (const auto& file : filesUnder(mProjectDir / "shaders", shaderMatch)) {
        mShaderRows.push_back(Row{captionFor(file), IconKind::Shader, true, false, {}, file});
    }

    mScriptRows.clear();
    auto scriptMatch = [](const auto& p) {
        std::string ext = lowerExtension(p);
        if (ext != ".cs" && ext != ".csproj") return false;
        std::string s = p.string();
        return s.find("/bin/") == std::string::npos && s.find("/obj/") == std::string::npos;
    };
    for (const auto& file : filesUnder(mProjectDir / "scripts", scriptMatch)) {
        mScriptRows.push_back(Row{captionFor(file), IconKind::Script, true, false, {}, file});
    }

    auto appendUnloaded = [this](std::vector<Row>& rows, const std::vector<std::filesystem::path>& files,
                                 const std::unordered_set<std::string>& loadedNames, IconKind kind) {
        for (const auto& file : files) {
            if (loadedNames.contains(file.filename().string())) continue;
            rows.push_back(Row{captionFor(file), kind, false, false, {}, file});
        }
    };

    appendUnloaded(mMaterialRows,
                   filesUnder(mProjectDir / "materials",
                              [](const auto& p) {
                                  return p.extension() == ".xml";
                              }),
                   loadedFilenames(mResourceManager.getLoaded<IMaterialAsset>()), IconKind::Material);

    auto textureMatch = [](const auto& p) {
        std::string ext = lowerExtension(p);
        return ext == ".png" || ext == ".jpg" || ext == ".jpeg";
    };
    std::unordered_set<std::string> loadedTextureNames = loadedFilenames(mResourceManager.getLoaded<ITextureAsset>());
    appendUnloaded(mTextureRows, filesUnder(mProjectDir / "textures", textureMatch), loadedTextureNames,
                   IconKind::Texture);
    appendUnloaded(mAtlasRows,
                   filesUnder(mProjectDir / "atlases",
                              [](const auto& p) {
                                  return p.extension() == ".xml";
                              }),
                   loadedFilenames(mResourceManager.getLoaded<ITextureAtlasAsset>()), IconKind::Texture);

    appendUnloaded(mMeshRows,
                   filesUnder(mProjectDir / "models",
                              [](const auto& p) {
                                  return p.extension() == ".obj" || hasSuffix(p, ".mesh.xml");
                              }),
                   loadedFilenames(mResourceManager.getLoaded<IMeshAsset>()), IconKind::Mesh);
    appendUnloaded(mEntityRows,
                   filesUnder(mProjectDir / "entities",
                              [](const auto& p) {
                                  return hasSuffix(p, ".entity.xml");
                              }),
                   loadedFilenames(mResourceManager.getLoaded<IEntityAsset>()), IconKind::Entity);
    appendUnloaded(mFontRows,
                   filesUnder(mProjectDir / "fonts",
                              [](const auto& p) {
                                  std::string ext = lowerExtension(p);
                                  return ext == ".ttf" || ext == ".otf";
                              }),
                   loadedFilenames(mResourceManager.getLoaded<IFontAsset>()), IconKind::Font);
    appendUnloaded(mSoundRows,
                   filesUnder(mProjectDir / "audio",
                              [](const auto& p) {
                                  std::string ext = lowerExtension(p);
                                  return ext == ".wav" || ext == ".mp3" || ext == ".ogg";
                              }),
                   loadedFilenames(mResourceManager.getLoaded<IAudioAsset>()), IconKind::Sound);

    appendUnloaded(mParticleRows,
                   filesUnder(mProjectDir / "particle_emitters",
                              [](const auto& p) {
                                  return p.extension() == ".xml";
                              }),
                   loadedFilenames(mResourceManager.getLoaded<IParticleEmitterAsset>()), IconKind::Particle);

    if (not mShowDefaults) {
        for (std::vector<Row>* rows : {&mMaterialRows, &mTextureRows, &mAtlasRows, &mMeshRows, &mEntityRows, &mFontRows,
                                       &mSoundRows, &mShaderRows, &mScriptRows, &mParticleRows}) {
            std::erase_if(*rows, [this](const Row& row) {
                return isEditorDefault(row.path);
            });
        }
    }
}

bool ResourceBrowserPanel::isEditorDefault(const std::filesystem::path& file) const {
    std::error_code ec;
    std::string relative = std::filesystem::relative(file, mProjectDir, ec).generic_string();
    if (ec) return false;

    for (std::string_view knownDefault : ProjectLayout::ceEditorDefaultAssetPaths) {
        if (relative == knownDefault) return true;
    }

    if (relative.starts_with("shaders/")) {
        std::ifstream in(file, std::ios::binary);
        std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        std::string_view view(text);
        if (view == ShaderTemplates::ceStarterVertexShader || view == ShaderTemplates::ceStarterFragmentShader)
            return true;
    }
    return false;
}

void ResourceBrowserPanel::drawNewMaterialModal() {
    if (ImGui::SmallButton("+ New Material")) {
        mNewMaterialNameInput = {};
        mNewMaterialModalRequested = true;
    }

    if (mNewMaterialModalRequested) {
        ImGui::OpenPopup("New Material");
        mNewMaterialModalRequested = false;
    }

    ImGui::SetNextWindowSize(ImVec2(360.0f, 0.0f), ImGuiCond_Appearing);
    if (ImGui::BeginPopupModal("New Material", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextUnformatted("Name:");
        ImGui::SetNextItemWidth(-1.0f);
        bool confirmed = ImGui::InputText("##NewMaterialNameInput", mNewMaterialNameInput.data(),
                                          mNewMaterialNameInput.size(), ImGuiInputTextFlags_EnterReturnsTrue);

        if (ImGui::Button("Create") || confirmed) {
            std::string name = mNewMaterialNameInput.data();
            if (name.ends_with(".xml")) name.resize(name.size() - 4);
            if (not name.empty()) {
                try {
                    createStarterMaterial(mProjectDir, name, mResourceManager);
                    refresh();
                    ImGui::CloseCurrentPopup();
                } catch (const std::exception& e) {
                    AELLO_LOG_WARNING("ResourceBrowserPanel", "Failed to create material {}: {}", name, e.what());
                }
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
}

void ResourceBrowserPanel::drawNewEmitterModal() {
    if (ImGui::SmallButton("+ New Emitter")) {
        mNewEmitterNameInput = {};
        mNewEmitterTexture.clear();
        mNewEmitterModalRequested = true;
    }

    if (mNewEmitterModalRequested) {
        ImGui::OpenPopup("New Emitter");
        mNewEmitterModalRequested = false;
    }

    ImGui::SetNextWindowSize(ImVec2(360.0f, 0.0f), ImGuiCond_Appearing);
    if (not ImGui::BeginPopupModal("New Emitter", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;

    ImGui::TextUnformatted("Name:");
    ImGui::SetNextItemWidth(-1.0f);
    ImGui::InputText("##NewEmitterNameInput", mNewEmitterNameInput.data(), mNewEmitterNameInput.size());

    std::vector<std::filesystem::path> textures = filesUnder(mProjectDir / "textures", [](const auto& p) {
        std::string ext = lowerExtension(p);
        return ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".ktx2";
    });
    ImGui::TextUnformatted("Texture:");
    ImGui::SetNextItemWidth(-1.0f);
    std::string preview = mNewEmitterTexture.empty() ? "(pick a texture)" : mNewEmitterTexture.filename().string();
    if (ImGui::BeginCombo("##NewEmitterTexture", preview.c_str())) {
        for (const std::filesystem::path& texture : textures) {
            if (ImGui::Selectable(texture.filename().string().c_str(), texture == mNewEmitterTexture))
                mNewEmitterTexture = texture;
        }
        ImGui::EndCombo();
    }
    if (textures.empty()) ImGui::TextDisabled("Add a texture to textures/ first.");

    std::string name = mNewEmitterNameInput.data();
    if (name.ends_with(".xml")) name.resize(name.size() - 4);
    ImGui::BeginDisabled(name.empty() || mNewEmitterTexture.empty());
    if (ImGui::Button("Create")) {
        try {
            registerAssetIds();
            createStarterParticleEmitter(
                mProjectDir, name, ProjectLayout::canonicalAssetRef(mNewEmitterTexture, mProjectDir), mResourceManager);
            refresh();
            ImGui::CloseCurrentPopup();
        } catch (const std::exception& e) {
            AELLO_LOG_WARNING("ResourceBrowserPanel", "Failed to create emitter {}: {}", name, e.what());
        }
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

void ResourceBrowserPanel::drawImportMtlButton() {
    if (not ImGui::SmallButton("+ Import .mtl")) return;

    FileDialog::requestPickOpenFile("Import .mtl", {"*.mtl"}, [this](std::optional<std::filesystem::path> picked) {
        if (not picked) return;
        try {
            auto mtl = mResourceManager.load<IMaterialAsset>(*picked);
            MaterialData data = *mtl->getData();

            std::filesystem::path texturesDir = mProjectDir / "textures";
            std::filesystem::create_directories(texturesDir);
            for (auto& [binding, texture] : data.textures) {
                auto* ds = std::get_if<MaterialTextureBinding::DirectSource>(&texture.source);
                if (not ds || ds->isId) continue;
                std::filesystem::path src(ds->ref);
                if (not std::filesystem::exists(src)) continue;
                std::filesystem::path dest = texturesDir / src.filename();
                std::error_code ec;
                if (not(std::filesystem::exists(dest) && std::filesystem::equivalent(src, dest, ec))) {
                    std::filesystem::copy_file(src, dest, std::filesystem::copy_options::overwrite_existing);
                }
                ds->ref = (std::filesystem::path("textures") / src.filename()).generic_string();
            }

            std::filesystem::path xmlPath = mProjectDir / "materials" / (picked->stem().string() + ".xml");
            std::filesystem::create_directories(xmlPath.parent_path());
            IMaterialAsset::writeNewFile(xmlPath, data);
            mResourceManager.load<IMaterialAsset>(xmlPath);
            refresh();
        } catch (const std::exception& e) {
            AELLO_LOG_WARNING("ResourceBrowserPanel", "Failed to import {}: {}", picked->string(), e.what());
        }
    });
}

void ResourceBrowserPanel::drawImportModelButton() {
    if (not ImGui::SmallButton("+ Import Model")) return;

    FileDialog::requestPickOpenFile("Import Model", {"*.obj"}, [this](std::optional<std::filesystem::path> picked) {
        if (not picked) return;
        try {
            const std::string stem = picked->stem().string();

            const std::filesystem::path modelsDir = mProjectDir / "models";
            const std::filesystem::path materialsDir = mProjectDir / "materials";
            const std::filesystem::path texturesDir = mProjectDir / "textures";
            std::filesystem::create_directories(modelsDir);
            std::filesystem::create_directories(materialsDir);
            std::filesystem::create_directories(texturesDir);

            auto copyInto = [](const std::filesystem::path& src, const std::filesystem::path& dest) {
                std::error_code ec;
                if (std::filesystem::exists(dest) && std::filesystem::equivalent(src, dest, ec)) return;
                std::filesystem::copy_file(src, dest, std::filesystem::copy_options::overwrite_existing);
            };

            copyInto(*picked, modelsDir / (stem + ".obj"));

            auto sourceMesh = mResourceManager.load<IMeshAsset>(*picked);
            std::vector<std::string> groups = sourceMesh->getMaterialNames();
            std::optional<std::filesystem::path> mtllib = sourceMesh->getMaterialLibraryPath();
            const bool haveMtl = mtllib && mtllib->extension() == ".mtl" && std::filesystem::exists(*mtllib);

            auto writeMaterial = [&](const std::string& materialStem, std::optional<std::string> mtlBlockName) {
                const std::filesystem::path xmlPath = materialsDir / (materialStem + ".xml");
                if (haveMtl) {
                    auto mtl = mtlBlockName ? mResourceManager.loadWithKey<IMaterialAsset>(
                                                  mtllib->string() + "#" + *mtlBlockName, *mtllib, *mtlBlockName)
                                            : mResourceManager.load<IMaterialAsset>(*mtllib);
                    MaterialData data = *mtl->getData();
                    for (auto& [binding, texture] : data.textures) {
                        auto* ds = std::get_if<MaterialTextureBinding::DirectSource>(&texture.source);
                        if (not ds || ds->isId) continue;
                        std::filesystem::path src(ds->ref);
                        if (not std::filesystem::exists(src)) continue;
                        copyInto(src, texturesDir / src.filename());
                        ds->ref = (std::filesystem::path("textures") / src.filename()).generic_string();
                    }
                    IMaterialAsset::writeNewFile(xmlPath, data);
                } else {
                    createStarterMaterial(mProjectDir, materialStem, mResourceManager);
                }
                mResourceManager.load<IMaterialAsset>(xmlPath);
                const std::string id = ProjectLayout::friendlyAssetId(xmlPath, mProjectDir);
                mResourceManager.registerAsset(id, xmlPath);
                return std::string(1, AssetId::ceIdPrefix) + id;
            };

            std::vector<SubmeshSpec> specs;
            if (groups.empty()) {
                specs.push_back(SubmeshSpec{stem, writeMaterial(stem, std::nullopt), true});
            } else {
                for (const std::string& group : groups) {
                    specs.push_back(SubmeshSpec{group, writeMaterial(stem + "_" + group, group), true});
                }
            }

            const std::filesystem::path meshXmlPath = modelsDir / (stem + ".mesh.xml");
            IMeshAsset::writeNewFile(meshXmlPath, specs, stem + ".obj", *picked);
            mResourceManager.load<IMeshAsset>(meshXmlPath);
            const std::string meshId = ProjectLayout::friendlyAssetId(meshXmlPath, mProjectDir);
            mResourceManager.registerAsset(meshId, meshXmlPath);

            refresh();
            if (mOnModelImported) mOnModelImported(std::string(1, AssetId::ceIdPrefix) + meshId);
        } catch (const std::exception& e) {
            AELLO_LOG_WARNING("ResourceBrowserPanel", "Failed to import model {}: {}", picked->string(), e.what());
        }
    });
}

void ResourceBrowserPanel::drawNewEntityButton() {
    if (ImGui::SmallButton("+ New Entity")) {
        FileDialog::requestPromptText("New Entity", "Name:", "NewEntity", [this](std::optional<std::string> name) {
            if (not name) return;
            std::string filename = name->ends_with(".entity.xml") ? *name : *name + ".entity.xml";
            std::filesystem::path path = mProjectDir / "entities" / filename;
            try {
                std::filesystem::create_directories(path.parent_path());
                EntityData data = EntityData{}.named(*name).at(Transform{});
                IEntityAsset::writeNewFile(path, data);
                mResourceManager.load<IEntityAsset>(path);
                refresh();
            } catch (const std::exception& e) {
                AELLO_LOG_WARNING("ResourceBrowserPanel", "Failed to create entity {}: {}", path.string(), e.what());
            }
        });
    }
}

void ResourceBrowserPanel::drawNewAtlasButton() {
    if (ImGui::SmallButton("+ New Atlas")) {
        importFile("New Atlas - Pick Texture", {"*.png", "*.jpg", "*.jpeg"}, "textures",
                   [this](const std::filesystem::path& p) {
                       mResourceManager.load<ITextureAsset>(p);
                       if (mOnNewAtlasRequested) mOnNewAtlasRequested(p);
                   });
    }
}

void ResourceBrowserPanel::drawImportButton(const char* label, const std::string& dialogTitle,
                                            const std::vector<std::string>& filterPatterns,
                                            const std::string& subdirName,
                                            const std::function<void(const std::filesystem::path&)>& load) {
    if (ImGui::SmallButton(label)) {
        importFile(dialogTitle, filterPatterns, subdirName, load);
    }
}

void ResourceBrowserPanel::importFile(const std::string& dialogTitle, const std::vector<std::string>& filterPatterns,
                                      const std::string& subdirName,
                                      const std::function<void(const std::filesystem::path&)>& load) {
    FileDialog::requestPickOpenFile(
        dialogTitle, filterPatterns, [this, subdirName, load](std::optional<std::filesystem::path> picked) {
            if (not picked) return;

            std::filesystem::path destDir = mProjectDir / subdirName;
            std::filesystem::path dest = destDir / picked->filename();
            try {
                std::filesystem::create_directories(destDir);
                std::error_code ec;
                bool alreadyInProject = std::filesystem::exists(dest) && std::filesystem::equivalent(*picked, dest, ec);
                if (not alreadyInProject) {
                    std::filesystem::copy_file(*picked, dest, std::filesystem::copy_options::overwrite_existing);
                }
                load(dest);
                refresh();
            } catch (const std::exception& e) {
                AELLO_LOG_WARNING("ResourceBrowserPanel", "Failed to import {}: {}", picked->string(), e.what());
            }
        });
}

bool ResourceBrowserPanel::drawRow(Row& row, int& column, int columns,
                                   const std::function<void(const std::filesystem::path&)>& load) {
    ImGui::PushID(&row);
    ImGui::BeginGroup();

    ImVec2 iconMin = ImGui::GetCursorScreenPos();
    ImVec2 iconMax(iconMin.x + ceIconSize, iconMin.y + ceIconSize);
    bool iconClicked = ImGui::InvisibleButton("##icon", ImVec2(ceIconSize, ceIconSize));
    bool iconHovered = ImGui::IsItemHovered();

    if (row.loaded && row.hasThumbnail && mAtlasTextureId != VK_NULL_HANDLE) {
        ImVec2 uv0(row.uv.offset.x, row.uv.offset.y);
        ImVec2 uv1(row.uv.offset.x + row.uv.scale.x, row.uv.offset.y + row.uv.scale.y);
        ImGui::GetWindowDrawList()->AddImage(reinterpret_cast<ImTextureID>(mAtlasTextureId), iconMin, iconMax, uv0,
                                             uv1);
    } else {
        drawGenericIcon(*ImGui::GetWindowDrawList(), iconMin, iconMax, row.kind);
    }

    if (iconHovered) {
        ImGui::GetWindowDrawList()->AddRect(iconMin, iconMax, IM_COL32(255, 255, 255, 180), 3.0f, 0, 2.0f);
        ImGui::SetTooltip("%s", row.path.empty() ? row.caption.c_str() : row.path.string().c_str());
    }

    bool changed = false;

    if (ImGui::BeginPopupContextItem("RowContextMenu")) {
        if (row.kind == IconKind::Entity && mOnPlaceEntityRequested) {
            if (ImGui::MenuItem("Place in Scene")) mOnPlaceEntityRequested(row.path);
            ImGui::Separator();
        }
        if (row.kind == IconKind::Texture && row.loaded && row.path.extension() != ".xml" && mOnNewAtlasRequested) {
            if (ImGui::MenuItem("New Atlas from this Texture")) mOnNewAtlasRequested(row.path);
            ImGui::Separator();
        }
        if (row.kind == IconKind::Texture && row.path.extension() == ".xml" && mOnEditAtlasRequested) {
            if (ImGui::MenuItem("Edit Atlas")) mOnEditAtlasRequested(row.path);
            ImGui::Separator();
        }

        if (row.kind == IconKind::Particle && mOnPlaceEmitterRequested) {
            if (ImGui::MenuItem("Add to Scene")) mOnPlaceEmitterRequested(row.path);
            ImGui::Separator();
        }

        bool canDuplicate = not row.path.empty();
        if (ImGui::MenuItem("Duplicate", nullptr, false, canDuplicate)) {
            std::filesystem::path duplicate = row.path;
            duplicate.replace_filename(duplicate.stem().string() + "_copy" + duplicate.extension().string());
            std::error_code ec;
            std::filesystem::copy_file(row.path, duplicate, std::filesystem::copy_options::skip_existing, ec);
            if (ec) {
                AELLO_LOG_WARNING("ResourceBrowserPanel", "Failed to duplicate {}: {}", row.path.string(),
                                  ec.message());
            } else {
                changed = true;
            }
        }

        if (ImGui::MenuItem("Delete", nullptr, false, not row.path.empty())) {
            if (row.loaded) mResourceManager.unload(AssetId{row.path});
            std::error_code ec;
            std::filesystem::remove(row.path, ec);
            if (ec) {
                AELLO_LOG_WARNING("ResourceBrowserPanel", "Failed to delete {}: {}", row.path.string(), ec.message());
            } else {
                changed = true;
            }
        }
        if (row.loaded) {
            ImGui::TextDisabled("(loaded - may still be used by the open scene)");
        }
        ImGui::EndPopup();
    }

    ImGui::PushTextWrapPos(ImGui::GetCursorPos().x + ceCellSize - 6.0f);
    ImGui::TextWrapped("%s", row.caption.c_str());
    ImGui::PopTextWrapPos();

    if (not row.loaded) {
        if (ImGui::SmallButton("Load")) {
            try {
                load(row.path);
                changed = true;
            } catch (const std::exception& e) {
                AELLO_LOG_WARNING("ResourceBrowserPanel", "Failed to load {}: {}", row.path.string(), e.what());
            }
        }
    } else if (row.kind == IconKind::Material && iconClicked) {
        if (mOnMaterialSelected) mOnMaterialSelected(mResourceManager.load<IMaterialAsset>(row.path));
    } else if (row.kind == IconKind::Shader && iconClicked && mOnShaderSelected) {
        mOnShaderSelected(row.path);
    } else if (row.kind == IconKind::Script && iconClicked && mOnScriptSelected) {
        mOnScriptSelected(row.path);
    }

    ImGui::EndGroup();
    ImGui::PopID();

    if (changed) refresh();

    ++column;
    if (column < columns)
        ImGui::SameLine(0.0f, 8.0f);
    else
        column = 0;

    return changed;
}

void ResourceBrowserPanel::drawTab(const char* title, std::vector<Row>& rows,
                                   const std::function<void(const std::filesystem::path&)>& load,
                                   const std::function<void()>& extraHeader) {
    if (not ImGui::BeginTabItem(title)) return;

    if (extraHeader) {
        extraHeader();
        ImGui::Separator();
    }

    if (rows.empty()) {
        ImGui::TextDisabled("(nothing here yet)");
    } else {
        float availWidth = ImGui::GetContentRegionAvail().x;
        int columns = std::max(1, static_cast<int>(availWidth / ceCellSize));
        int column = 0;
        for (size_t i = 0; i < rows.size(); ++i) {
            if (drawRow(rows[i], column, columns, load)) break;
        }
        if (column != 0) ImGui::NewLine();
    }

    ImGui::EndTabItem();
}

void ResourceBrowserPanel::draw() {
    if (mAtlasTextureId == VK_NULL_HANDLE && mAtlasHandle.texture) {
        auto& vulkanTexture = dynamic_cast<VulkanTexture&>(*mAtlasHandle.texture);
        mAtlasTextureId = ImGui_ImplVulkan_AddTexture(vulkanTexture.getSampler(), vulkanTexture.getImageView(),
                                                      VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    }

    ImGui::Begin("Resources");

    if (mProjectDir.empty()) {
        ImGui::TextDisabled("No project folder open - File > Open Project Folder...");
        ImGui::End();
        return;
    }
    ImGui::TextDisabled("%s", mProjectDir.string().c_str());

    if (ImGui::BeginTabBar("ResourceTabs")) {
        drawTab(
            "Materials", mMaterialRows,
            [this](const std::filesystem::path& p) {
                mResourceManager.load<IMaterialAsset>(p);
            },
            [this]() {
                drawNewMaterialModal();
                ImGui::SameLine();
                drawImportMtlButton();
            });
        drawTab(
            "Textures", mTextureRows,
            [this](const std::filesystem::path& p) {
                mResourceManager.load<ITextureAsset>(p);
            },
            [this]() {
                drawImportButton("+ Add Texture", "Add Texture", {"*.png", "*.jpg", "*.jpeg"}, "textures",
                                 [this](const std::filesystem::path& p) {
                                     mResourceManager.load<ITextureAsset>(p);
                                 });
            });
        drawTab(
            "Atlases", mAtlasRows,
            [this](const std::filesystem::path& p) {
                mResourceManager.load<ITextureAtlasAsset>(p);
                mResourceManager.registerAtlasManifest(p);
            },
            [this]() {
                drawImportButton("+ Add Atlas", "Add Atlas", {"*.xml"}, "atlases",
                                 [this](const std::filesystem::path& p) {
                                     mResourceManager.load<ITextureAtlasAsset>(p);
                                     mResourceManager.registerAtlasManifest(p);
                                 });
                ImGui::SameLine();
                drawNewAtlasButton();
            });
        drawTab(
            "Meshes", mMeshRows,
            [this](const std::filesystem::path& p) {
                mResourceManager.load<IMeshAsset>(p);
            },
            [this]() {
                drawImportButton("+ Add Mesh", "Add Mesh", {"*.obj"}, "models", [this](const std::filesystem::path& p) {
                    mResourceManager.load<IMeshAsset>(p);
                });
                ImGui::SameLine();
                drawImportModelButton();
            });
        drawTab(
            "Entities", mEntityRows,
            [this](const std::filesystem::path& p) {
                mResourceManager.load<IEntityAsset>(p);
            },
            [this]() {
                drawNewEntityButton();
                ImGui::SameLine();
                drawImportButton("+ Add Entity", "Add Entity", {"*.entity.xml"}, "entities",
                                 [this](const std::filesystem::path& p) {
                                     mResourceManager.load<IEntityAsset>(p);
                                 });
            });
        drawTab(
            "Fonts", mFontRows,
            [this](const std::filesystem::path& p) {
                mResourceManager.load<IFontAsset>(p);
            },
            [this]() {
                drawImportButton("+ Add Font", "Add Font", {"*.ttf", "*.otf"}, "fonts",
                                 [this](const std::filesystem::path& p) {
                                     mResourceManager.load<IFontAsset>(p);
                                 });
            });
        drawTab(
            "Sounds", mSoundRows,
            [this](const std::filesystem::path& p) {
                mResourceManager.load<IAudioAsset>(p);
            },
            [this]() {
                drawImportButton("+ Add Sound", "Add Sound", {"*.wav", "*.mp3", "*.ogg"}, "audio",
                                 [this](const std::filesystem::path& p) {
                                     mResourceManager.load<IAudioAsset>(p);
                                 });
            });
        drawTab(
            "Particles", mParticleRows,
            [this](const std::filesystem::path& p) {
                mResourceManager.load<IParticleEmitterAsset>(p);
            },
            [this]() {
                drawNewEmitterModal();
                ImGui::SameLine();
                drawImportButton("+ Add Emitter", "Add Emitter", {"*.xml"}, "particle_emitters",
                                 [this](const std::filesystem::path& p) {
                                     mResourceManager.load<IParticleEmitterAsset>(p);
                                 });
                ImGui::TextDisabled("Right-click a loaded emitter to add it to the scene.");
            });
        drawTab(
            "Shaders", mShaderRows,
            [](const std::filesystem::path&) {
            },
            [this]() {
                if (mOnShaderSelected && ImGui::SmallButton("+ New Shader")) {
                    ShaderPickerModal::request(mProjectDir / "shaders", ShaderPickerModal::Stage::Vertex,
                                               [this](std::filesystem::path spvPath) {
                                                   refresh();
                                                   if (mOnShaderSelected) mOnShaderSelected(spvPath);
                                               });
                }
            });
        drawTab(
            "Scripts", mScriptRows,
            [](const std::filesystem::path&) {
            },
            [this]() {
                if (mOnNewScriptRequested && ImGui::SmallButton("+ New Script")) {
                    FileDialog::requestPromptText("New Script", "Class name:", "NewScript",
                                                  [this](std::optional<std::string> name) {
                                                      if (name && mOnNewScriptRequested) mOnNewScriptRequested(*name);
                                                  });
                }
            });
        ImGui::EndTabBar();
    }

    ImGui::End();
}

} // namespace Aello::Edit
