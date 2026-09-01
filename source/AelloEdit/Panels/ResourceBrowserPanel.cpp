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

    // GPU-native texture cache: PNG/JPEG textures loaded from here on are
    // transparently transcoded to BC7 .ktx2 under this hidden folder (ignored
    // by version control) and loaded from there afterwards.
    mResourceManager.setTextureCacheDirectory(dir / ".aello_cache" / "textures");

    // An asset already loaded (via a Load button below) that's then edited on disk -
    // outside AelloEdit, e.g. in an image editor - re-reads on its own from here on
    // (Aello::Application::run() already polls checkForChanges() every frame and
    // dispatches AssetReloadedEvent to every layer's onAssetReloaded() - see
    // ChromeLayer's own override, which calls onAssetReloaded() above). Note this is
    // NOT wired via ResourceManager::setEventCallback() directly - Application::run()
    // overwrites that with its own dispatcher immediately after onInit() returns.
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

void ResourceBrowserPanel::rebuildRows() {
    // Keep friendly ids in sync with disk on every refresh (cheap - a few small
    // directory walks - and refresh() only fires on real disk changes or user
    // actions, not per frame).
    registerAssetIds();

    struct Pending {
        std::string atlasKey;
        Row row;
    };

    Aello::GUI::DebugPreviewAtlas debugAtlas;
    auto iconPx = static_cast<uint32_t>(ceIconSize);

    // --- Materials: baked lit sphere, shaded by the material's own albedo/roughness/metallic/emissive.
    std::vector<Pending> materialPending;
    for (const auto& material : mResourceManager.getLoaded<IMaterialAsset>()) {
        std::string key = "material:" + material->getPath().string();
        auto pixels = bakeLitSpherePixels(iconPx, glm::vec3(material->getAlbedo()), material->getRoughness(),
                                          material->getMetallic(), material->getEmissive());
        auto tex = std::make_shared<ITextureAsset>(iconPx, iconPx, ITexture::Format::RGBA8, std::move(pixels),
                                                   mResourceManager.getImageDecoders());
        debugAtlas.addSource(key, tex, glm::uvec2(iconPx, iconPx));
        materialPending.push_back(Pending{
            key,
            Row{material->getPath().filename().string(), IconKind::Material, true, true, {}, material->getPath()}});
    }

    // --- Plain textures as textured quads.
    std::vector<Pending> texturePending;
    for (const auto& texture : mResourceManager.getLoaded<ITextureAsset>()) {
        std::string key = "texture:" + texture->getPath().string();
        debugAtlas.addSource(key, texture, glm::uvec2(iconPx, iconPx));
        texturePending.push_back(Pending{
            key, Row{texture->getPath().filename().string(), IconKind::Texture, true, true, {}, texture->getPath()}});
    }

    // --- Atlas manifests: the whole packed canvas, on their own tab.
    std::vector<Pending> atlasPending;
    for (const auto& atlas : mResourceManager.getLoaded<ITextureAtlasAsset>()) {
        std::string key = "atlas:" + atlas->getPath().string();
        auto wholeCanvas =
            std::make_shared<ITextureAsset>(atlas->getWidth(), atlas->getHeight(), ITexture::Format::RGBA8,
                                            *atlas->getPixels(), mResourceManager.getImageDecoders());
        debugAtlas.addSource(key, wholeCanvas, glm::uvec2(iconPx, iconPx));
        atlasPending.push_back(Pending{
            key, Row{atlas->getPath().filename().string(), IconKind::Texture, true, true, {}, atlas->getPath()}});
    }

    // --- Fonts: the font's own real "Aa" glyphs.
    std::vector<Pending> fontPending;
    for (const auto& font : mResourceManager.getLoaded<IFontAsset>()) {
        std::string key = "font:" + font->getPath().string();
        auto pixels = bakeFontGlyphPreviewPixels(*font->getAtlasData(), iconPx);
        auto tex = std::make_shared<ITextureAsset>(iconPx, iconPx, ITexture::Format::RGBA8, std::move(pixels),
                                                   mResourceManager.getImageDecoders());
        debugAtlas.addSource(key, tex, glm::uvec2(iconPx, iconPx));
        fontPending.push_back(
            Pending{key, Row{font->getPath().filename().string(), IconKind::Font, true, true, {}, font->getPath()}});
    }

    // --- Meshes/Entities/Sounds: no useful single-image preview - always the
    //     generic per-kind icon, loaded or not (see PreviewIcons.hpp).
    std::vector<Row> meshRows;
    for (const auto& mesh : mResourceManager.getLoaded<IMeshAsset>())
        meshRows.push_back(Row{mesh->getPath().filename().string(), IconKind::Mesh, true, false, {}, mesh->getPath()});

    std::vector<Row> entityRows;
    for (const auto& entity : mResourceManager.getLoaded<IEntityAsset>())
        entityRows.push_back(
            Row{entity->getPath().filename().string(), IconKind::Entity, true, false, {}, entity->getPath()});

    std::vector<Row> soundRows;
    for (const auto& audio : mResourceManager.getLoaded<IAudioAsset>())
        soundRows.push_back(
            Row{audio->getPath().filename().string(), IconKind::Sound, true, false, {}, audio->getPath()});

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

    // The previous atlas texture (if any) is only safe to drop from ImGui's Vulkan
    // backend once a NEW one has replaced it here - reset so draw() re-registers it.
    if (mAtlasTextureId != VK_NULL_HANDLE) {
        ImGui_ImplVulkan_RemoveTexture(mAtlasTextureId);
        mAtlasTextureId = VK_NULL_HANDLE;
    }
    mAtlasHandle = newHandle;

    if (mProjectDir.empty()) {
        mShaderRows.clear();
        return;
    }

    // --- Shaders: not ResourceManager-tracked assets at all (IRenderer caches
    //     shaders directly by path, keyed outside the IAsset system) - so this
    //     is a pure filesystem walk of the project's shaders/ directory, no
    //     loaded/unloaded distinction (every row shows the generic icon and is
    //     immediately clickable to open for editing).
    mShaderRows.clear();
    auto shaderMatch = [](const auto& p) {
        std::string ext = lowerExtension(p);
        return ext == ".hlsl" || ext == ".vert" || ext == ".frag" || ext == ".geom" || ext == ".comp" || ext == ".glsl";
    };
    for (const auto& file : filesUnder(mProjectDir / "shaders", shaderMatch)) {
        mShaderRows.push_back(Row{file.filename().string(), IconKind::Shader, true, false, {}, file});
    }

    // --- Append "found on disk, not yet loaded" rows - a generic icon each, with
    //     a Load button, discovered by walking this project's own conventional
    //     materials/textures/atlases/models/entities/fonts/audio subdirectories.
    auto appendUnloaded = [](std::vector<Row>& rows, const std::vector<std::filesystem::path>& files,
                             const std::unordered_set<std::string>& loadedNames, IconKind kind) {
        for (const auto& file : files) {
            if (loadedNames.contains(file.filename().string())) continue;
            rows.push_back(Row{file.filename().string(), kind, false, false, {}, file});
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
                                  return p.extension() == ".obj";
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
            if (not name.empty()) {
                std::string materialFileName = name.ends_with(".xml") ? name : name + ".xml";
                std::filesystem::path path = mProjectDir / "materials" / materialFileName;
                try {
                    std::filesystem::create_directories(path.parent_path());

                    // A brand-new project has no shaders of its own yet - generate a
                    // real, dedicated, immediately-editable starter vertex/fragment
                    // pair for this material (see ShaderTemplates.hpp) rather than
                    // referencing a path (e.g. "shaders/lit_vert.spv") that may not
                    // exist, and compile them right away so the material is usable
                    // as soon as it's created.
                    std::filesystem::path shadersDir = mProjectDir / "shaders";
                    std::filesystem::create_directories(shadersDir);

                    std::filesystem::path vertSource = shadersDir / (name + "_vert.hlsl");
                    std::filesystem::path fragSource = shadersDir / (name + "_frag.hlsl");
                    std::ofstream(vertSource, std::ios::binary | std::ios::trunc)
                        << ShaderTemplates::ceStarterVertexShader;
                    std::ofstream(fragSource, std::ios::binary | std::ios::trunc)
                        << ShaderTemplates::ceStarterFragmentShader;

                    std::filesystem::path vertSpv = vertSource;
                    vertSpv.replace_extension(".spv");
                    std::filesystem::path fragSpv = fragSource;
                    fragSpv.replace_extension(".spv");

                    ShaderCompiler::Result vertResult = ShaderCompiler::compile(vertSource, vertSpv);
                    if (not vertResult.success) {
                        AELLO_LOG_WARNING("ResourceBrowserPanel", "Starter vertex shader for {} failed to compile: {}",
                                          name, vertResult.log);
                    }
                    ShaderCompiler::Result fragResult = ShaderCompiler::compile(fragSource, fragSpv);
                    if (not fragResult.success) {
                        AELLO_LOG_WARNING("ResourceBrowserPanel",
                                          "Starter fragment shader for {} failed to compile: {}", name, fragResult.log);
                    }

                    MaterialData defaultData;
                    defaultData.vertexShader = (std::filesystem::path("shaders") / vertSpv.filename()).string();
                    defaultData.fragmentShader = (std::filesystem::path("shaders") / fragSpv.filename()).string();
                    IMaterialAsset::writeNewFile(path, defaultData);
                    mResourceManager.load<IMaterialAsset>(path);
                    refresh();
                    ImGui::CloseCurrentPopup();
                } catch (const std::exception& e) {
                    AELLO_LOG_WARNING("ResourceBrowserPanel", "Failed to create material {}: {}", path.string(),
                                      e.what());
                }
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
}

void ResourceBrowserPanel::drawImportMtlButton() {
    if (not ImGui::SmallButton("+ Import .mtl")) return;

    FileDialog::requestPickOpenFile("Import .mtl", {"*.mtl"}, [this](std::optional<std::filesystem::path> picked) {
        if (not picked) return;
        try {
            // Load in place so map_Kd/map_Ke resolve next to the .mtl, then
            // convert to a standalone <Material> XML in this project.
            auto mtl = mResourceManager.load<IMaterialAsset>(*picked);
            MaterialData data = *mtl->getData();

            std::filesystem::path texturesDir = mProjectDir / "textures";
            std::filesystem::create_directories(texturesDir);
            for (auto& [binding, texPath] : data.texturePaths) {
                std::filesystem::path src(texPath);
                if (not std::filesystem::exists(src)) continue;
                std::filesystem::path dest = texturesDir / src.filename();
                std::error_code ec;
                if (not(std::filesystem::exists(dest) && std::filesystem::equivalent(src, dest, ec))) {
                    std::filesystem::copy_file(src, dest, std::filesystem::copy_options::overwrite_existing);
                }
                texPath = (std::filesystem::path("textures") / src.filename()).string();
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

void ResourceBrowserPanel::drawNewEntityButton() {
    if (ImGui::SmallButton("+ New Entity")) {
        FileDialog::requestPromptText("New Entity", "Name:", "NewEntity", [this](std::optional<std::string> name) {
            if (not name) return;
            std::string filename = name->ends_with(".entity.xml") ? *name : *name + ".entity.xml";
            std::filesystem::path path = mProjectDir / "entities" / filename;
            try {
                std::filesystem::create_directories(path.parent_path());
                EntityData data;
                data.name = *name;
                data.transform = Transform{};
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
                // The pick may already be the project file itself (e.g. "New
                // Atlas" on a texture that's already under textures/) - reuse it
                // in place rather than copy_file() erroring on same-file copy.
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
    // InvisibleButton (not Dummy) so a row's icon is both clickable and
    // hoverable/right-clickable - see the click/hover/context-menu handling below.
    bool iconClicked = ImGui::InvisibleButton("##icon", ImVec2(ceIconSize, ceIconSize));
    bool iconHovered = ImGui::IsItemHovered();

    // mAtlasTextureId only names a valid registered descriptor set for a row that
    // actually got packed (hasThumbnail) - drawing Image() against it otherwise
    // would sample an unregistered/null texture ID and hard-fail Vulkan validation.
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
        // Textures and atlases share IconKind::Texture - tell them apart by the
        // manifest .xml extension. A plain image can seed a new atlas; an atlas
        // manifest can be reopened for editing.
        if (row.kind == IconKind::Texture && row.loaded && row.path.extension() != ".xml" && mOnNewAtlasRequested) {
            if (ImGui::MenuItem("New Atlas from this Texture")) mOnNewAtlasRequested(row.path);
            ImGui::Separator();
        }
        if (row.kind == IconKind::Texture && row.path.extension() == ".xml" && mOnEditAtlasRequested) {
            if (ImGui::MenuItem("Edit Atlas")) mOnEditAtlasRequested(row.path);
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
            // A loaded asset is first evicted from the ResourceManager (any live
            // shared_ptr a renderable holds keeps it alive until released - see
            // ResourceManager::unload()); then the file itself is removed.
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
            // A Load click's refresh() rebuilds `rows` (mMaterialRows/mTextureRows/...)
            // in place mid-loop - stop this frame's iteration right there rather than
            // keep indexing into content that just changed out from under it.
            if (drawRow(rows[i], column, columns, load)) break;
        }
        if (column != 0) ImGui::NewLine();
    }

    ImGui::EndTabItem();
}

void ResourceBrowserPanel::draw() {
    // Lazy (re-)registration: either the very first draw() (mAtlasHandle starts empty
    // but valid - an empty atlas), or the atlas was just rebuilt by refresh() and the
    // previous registration was already torn down there.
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
        ImGui::EndTabBar();
    }

    ImGui::End();
}

} // namespace Aello::Edit
