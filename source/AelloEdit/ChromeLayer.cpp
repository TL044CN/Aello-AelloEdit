/**
 * @file ChromeLayer.cpp
 * @author Shodan
 * @brief Hosts AelloEdit's editor shell - dockspace, menu bar, toolbar, and panels
 * @version 0.2
 * @date 2026-08-23
 *
 * @copyright Copyright (c) 2026
 *
 */
#include "AelloEdit/ChromeLayer.hpp"

#include "AelloEdit/ComponentDrawRegistry.hpp"
#include "AelloEdit/FileDialog.hpp"
#include "AelloEdit/ProjectLayout.hpp"
#include "AelloEdit/Panels/MaterialPickerModal.hpp"
#include "AelloEdit/Panels/MeshPickerModal.hpp"
#include "AelloEdit/Panels/ShaderPickerModal.hpp"
#include "AelloEdit/Panels/TexturePickerModal.hpp"

#include <Aello_GUI/Debug/AssetPreviewLayer.hpp>

#include <Aello/Core/Logger.hpp>
#include <Aello/Event/AssetReloadedEvent.hpp>
#include <Aello/Resource/ResourceManager.hpp>
#include <Aello/World/IEntityAsset.hpp>
#include <Aello/World/IWorldAsset.hpp>

#include <imgui.h>
#include <imgui_internal.h> // DockBuilder* - programmatic default layout, see buildDefaultDockLayout()

#include <cstdlib>
#include <filesystem>
#include <optional>
#include <string>

namespace {

/// @brief Lay out the panel docks the first time the app ever runs
void buildDefaultDockLayout(ImGuiID dockspaceId) {
    ImGui::DockBuilderRemoveNode(dockspaceId);
    ImGui::DockBuilderAddNode(dockspaceId, ImGuiDockNodeFlags_DockSpace);
    ImGui::DockBuilderSetNodeSize(dockspaceId, ImGui::GetMainViewport()->WorkSize);

    ImGuiID center = dockspaceId;
    ImGuiID left = ImGui::DockBuilderSplitNode(center, ImGuiDir_Left, 0.2f, nullptr, &center);
    ImGuiID right = ImGui::DockBuilderSplitNode(center, ImGuiDir_Right, 0.25f, nullptr, &center);
    ImGuiID bottom = ImGui::DockBuilderSplitNode(center, ImGuiDir_Down, 0.3f, nullptr, &center);

    ImGui::DockBuilderDockWindow("Inspector", left);
    ImGui::DockBuilderDockWindow("Scene", right);
    ImGui::DockBuilderDockWindow("Worlds", right); // sibling tab alongside Scene
    ImGui::DockBuilderDockWindow("Resources", bottom);
    ImGui::DockBuilderDockWindow("Viewport", center);

    ImGui::DockBuilderFinish(dockspaceId);
}

} // namespace

namespace Aello::Edit {

ChromeLayer::ChromeLayer(ResourceManager& resourceManager, IRenderer& renderer, SceneViewportLayer& sceneViewport,
                         Aello::GUI::AssetPreviewLayer& previewLayer, Aello::GUI::ImGuiLayer& imguiLayer)
    : mResourceManager(resourceManager), mSceneViewport(sceneViewport), mPreviewLayer(previewLayer),
    mResourceBrowser(resourceManager, renderer), mWorlds(resourceManager) {
    registerComponentDraws();

    mInspector.setScene(&mSceneViewport);
    mScene.setScene(&mSceneViewport);
    mViewport.setScene(&mSceneViewport);
    mViewport.setImGuiLayer(&imguiLayer);
    mScene.setOnEntitySelected([this]() {
        mLeftPanelMode = LeftPanelMode::Entity;
    });
    mViewport.setOnEntitySelected([this]() {
        mLeftPanelMode = LeftPanelMode::Entity;
    });
    mWorlds.setOnWorldSelected([this](const std::filesystem::path& path) {
        mSceneViewport.openWorld(path);
    });
    mWorlds.setOnWorldDeleted([this](const std::filesystem::path& path) {
        if (mSceneViewport.getOpenWorldPath() == path) mSceneViewport.closeWorld();
    });
    mScene.setOnConvertToPrefab([this](Entity entity) {
        FileDialog::requestPromptText("Convert to Prefab", "Prefab name:", mSceneViewport.getEntityLabel(entity),
                                      [this, entity](std::optional<std::string> name) {
                                          if (not name) return;
                                          if (mSceneViewport.convertToPrefab(entity, *name)) mResourceBrowser.refresh();
                                      });
    });
    mScene.setOnAddPrimitive([this](PrimitiveKind kind) {
        Entity entity = mSceneViewport.addPrimitive(kind);
        mResourceBrowser.refresh();
        mSceneViewport.select(entity);
        mLeftPanelMode = LeftPanelMode::Entity;
    });

    mMaterialEditor.setup(resourceManager, renderer, previewLayer);
    mResourceBrowser.setOnMaterialSelected([this](std::shared_ptr<IMaterialAsset> material) {
        mMaterialEditor.select(std::move(material));
        mLeftPanelMode = LeftPanelMode::Material;
    });
    mMaterialEditor.setOnShaderChosen([this](const std::filesystem::path& path) {
        mShaderEditor.openFromCompiledPath(path);
    });
    mMaterialEditor.setOnEditCurrentShaderRequested([this](const std::filesystem::path& path) {
        mShaderEditor.openFromCompiledPath(path);
        mLeftPanelMode = LeftPanelMode::Shader;
    });
    mMaterialEditor.setOnSaved([this](std::filesystem::path path) {
        mResourceBrowser.refresh();
        mSceneViewport.notifyAssetChanged(path);
    });
    mResourceBrowser.setOnShaderSelected([this](std::filesystem::path path) {
        mShaderEditor.openShaderSource(path);
        mLeftPanelMode = LeftPanelMode::Shader;
    });
    mResourceBrowser.setOnPlaceEntityRequested([this](std::filesystem::path path) {
        mPendingPrefabPlacement = std::move(path);
    });

    mAtlasEditor.setup(resourceManager, renderer);
    mAtlasEditor.setOnSaved([this]() {
        mResourceBrowser.refresh();
    });
    mResourceBrowser.setOnNewAtlasRequested([this](std::filesystem::path path) {
        mAtlasEditor.open(path);
    });
    mResourceBrowser.setOnEditAtlasRequested([this](std::filesystem::path path) {
        mAtlasEditor.openExisting(path);
    });
}

bool ChromeLayer::onAssetReloaded(const AssetReloadedEvent& /*event*/) {
    mResourceBrowser.onAssetReloaded();
    mWorlds.refresh();
    return false;
}

void ChromeLayer::onAttach(IRenderer& /*renderer*/) {}

void ChromeLayer::onDetach() {}

void ChromeLayer::drawMenuBar() {
    if (not ImGui::BeginMenuBar()) return;

    if (ImGui::BeginMenu("File")) {
        if (ImGui::MenuItem("New Project...")) {
            FileDialog::requestPickDirectory(
                "New Project - Choose Location", [this](std::optional<std::filesystem::path> parentDir) {
                    if (not parentDir) return;
                    FileDialog::requestPromptText("New Project", "Project name:", "MyProject",
                                                  [this, parentDir](std::optional<std::string> name) {
                                                      if (not name) return;
                                                      std::filesystem::path projectDir = *parentDir / *name;
                                                      createProjectScaffold(projectDir);
                                                      openProject(projectDir);
                                                  });
                });
        }
        if (ImGui::MenuItem("Open Project Folder...")) {
            FileDialog::requestPickDirectory("Open Project Folder", [this](std::optional<std::filesystem::path> dir) {
                if (dir) openProject(*dir);
            });
        }
        if (ImGui::MenuItem("Open World or Entity...")) {
            FileDialog::requestPickOpenFile(
                "Open World or Entity", {"*.world.xml", "*.entity.xml"},
                [this](std::optional<std::filesystem::path> path) {
                    if (not path) return;
                    std::string name = path->filename().string();
                    try {
                        if (name.ends_with(".world.xml")) {
                            mResourceManager.load<IWorldAsset>(*path);
                            mWorlds.refresh();
                            mSceneViewport.openWorld(*path);
                        } else if (name.ends_with(".entity.xml")) {
                            mResourceManager.load<IEntityAsset>(*path);
                            mResourceBrowser.refresh();
                        } else {
                            AELLO_LOG_WARNING("ChromeLayer", "{} is neither a *.world.xml nor *.entity.xml path", name);
                        }
                    } catch (const std::exception& e) {
                        AELLO_LOG_WARNING("ChromeLayer", "Failed to open {}: {}", path->string(), e.what());
                    }
                });
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Exit")) {
            std::exit(0);
        }
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Edit")) {
        ImGui::MenuItem("(nothing to edit yet)", nullptr, false, false);
        ImGui::EndMenu();
    }

    ImGui::EndMenuBar();
}

void ChromeLayer::drawToolbar() {
    using PlayState = SceneViewportLayer::PlayState;
    using GizmoMode = SceneViewportLayer::GizmoMode;

    ImGui::BeginChild("Toolbar", ImVec2(0.0f, 28.0f), false, ImGuiWindowFlags_NoScrollbar);

    const PlayState state = mSceneViewport.getPlayState();
    ImGui::BeginDisabled(not mSceneViewport.hasWorldOpen());

    ImGui::BeginDisabled(state == PlayState::Playing);
    if (ImGui::Button("Play")) mSceneViewport.play();
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(state != PlayState::Playing);
    if (ImGui::Button("Pause")) mSceneViewport.pause();
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(state == PlayState::Stopped);
    if (ImGui::Button("Stop")) mSceneViewport.stop();
    ImGui::EndDisabled();

    ImGui::SameLine();
    ImGui::TextUnformatted("|");
    ImGui::SameLine();

    // Gizmo mode for the in-viewport manipulator - the active one is tinted.
    const GizmoMode gizmo = mSceneViewport.getGizmoMode();
    auto modeButton = [&](const char* label, GizmoMode mode) {
        bool active = gizmo == mode;
        if (active) ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
        if (ImGui::Button(label)) mSceneViewport.setGizmoMode(mode);
        if (active) ImGui::PopStyleColor();
        ImGui::SameLine();
        };
    modeButton("Select", GizmoMode::None);
    modeButton("Move", GizmoMode::Translate);
    modeButton("Rotate", GizmoMode::Rotate);
    modeButton("Scale", GizmoMode::Scale);
    ImGui::NewLine();

    ImGui::EndDisabled();
    ImGui::EndChild();
    ImGui::Separator();
}

void ChromeLayer::openProject(const std::filesystem::path& dir) {
    mResourceManager.setBaseDirectory(dir);
    mResourceBrowser.openProjectDirectory(dir);
    mWorlds.setProjectDirectory(dir);
    mShaderEditor.setProjectDirectory(dir);
    mMaterialEditor.setProjectDirectory(dir);
    mAtlasEditor.setProjectDirectory(dir);
    setComponentDrawProjectDirectory(dir);
}

void ChromeLayer::createProjectScaffold(const std::filesystem::path& dir) {
    for (std::string_view sub : ProjectLayout::ceScaffoldDirs) {
        std::filesystem::create_directories(dir / sub);
    }
}

void ChromeLayer::onRender(IRenderer& renderer) {
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    ImGui::SetNextWindowViewport(viewport->ID);

    ImGuiWindowFlags hostFlags = ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoTitleBar |
        ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus |
        ImGuiWindowFlags_MenuBar;

    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::Begin("AelloEditDockHost", nullptr, hostFlags);
    ImGui::PopStyleVar(3);

    drawMenuBar();
    drawToolbar();
    FileDialog::draw();
    ShaderPickerModal::draw();
    MaterialPickerModal::draw();
    MeshPickerModal::draw();
    TexturePickerModal::draw();
    mAtlasEditor.draw();

    // The material editor's offscreen preview only renders while it has a selection.
    mPreviewLayer.setActive(mLeftPanelMode == LeftPanelMode::Material && mMaterialEditor.hasSelection());

    ImGuiID dockspaceId = ImGui::GetID("AelloEditDockspace");
    if (not ImGui::DockBuilderGetNode(dockspaceId)) buildDefaultDockLayout(dockspaceId);
    ImGui::DockSpace(dockspaceId);

    ImGui::End();

    mResourceBrowser.draw();
    mScene.draw();
    mWorlds.draw();
    mViewport.draw();

    ImGui::Begin("Inspector");
    switch (mLeftPanelMode) {
    case LeftPanelMode::Entity:
        mInspector.drawContent();
        break;
    case LeftPanelMode::Material:
        mMaterialEditor.drawContent();
        break;
    case LeftPanelMode::Shader:
        mShaderEditor.drawContent(renderer);
        break;
    }
    ImGui::End();
}

void ChromeLayer::onUpdate(float /*deltaTime*/, IRenderer& renderer) {
    if (mPendingPrefabPlacement) {
        std::filesystem::path path = std::move(*mPendingPrefabPlacement);
        mPendingPrefabPlacement.reset();
        std::string prefabRef = ProjectLayout::friendlyAssetId(path, mResourceBrowser.getProjectDirectory());
        try {
            Entity entity = mSceneViewport.placePrefab(prefabRef, renderer);
            mSceneViewport.select(entity);
            mLeftPanelMode = LeftPanelMode::Entity;
        } catch (const std::exception& e) {
            AELLO_LOG_WARNING("ChromeLayer", "Failed to place prefab {}: {}", prefabRef, e.what());
        }
    }
}

} // namespace Aello::Edit
