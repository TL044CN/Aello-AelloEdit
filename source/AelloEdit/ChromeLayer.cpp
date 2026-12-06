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
#include "AelloEdit/Panels/AudioPickerModal.hpp"
#include "AelloEdit/Panels/MaterialPickerModal.hpp"
#include "AelloEdit/Panels/MeshPickerModal.hpp"
#include "AelloEdit/Panels/ParticleEmitterPickerModal.hpp"
#include "AelloEdit/Panels/ScriptPickerModal.hpp"
#include "AelloEdit/Panels/ShaderPickerModal.hpp"
#include "AelloEdit/Panels/TexturePickerModal.hpp"

#include <Aello/Core/Logger.hpp>
#include <Aello/Event/AssetReloadedEvent.hpp>
#include <Aello/Resource/ResourceManager.hpp>
#include <Aello/World/IEntityAsset.hpp>
#include <Aello/World/IWorldAsset.hpp>
#include <Aello_GUI/Debug/AssetPreviewLayer.hpp>

#if defined(AELLO_EDIT_HAS_SCRIPTING) && defined(AELLO_SCRIPT_HAS_MANAGED)
#include <Aello_Script/IScriptAsset.hpp>
#include <Aello_Script/Managed/ScriptScaffold.hpp>
#endif

#include <imgui.h>
#include <imgui_internal.h> // DockBuilder* - programmatic default layout, see buildDefaultDockLayout()

#include <ImGuizmo.h>

#include <cstdlib>
#include <filesystem>
#include <optional>
#include <string>
#include <system_error>

namespace {

/// @brief Toolbar icon kinds.
enum class ToolIcon { Play, Pause, Stop, Select, Move, Rotate, Scale, Collider, NewEntity, Primitive };

void drawToolGlyph(ImDrawList* dl, ImVec2 c, float r, ToolIcon icon, ImU32 col) {
    auto pt = [&](float x, float y) {
        return ImVec2(c.x + x * r, c.y + y * r);
    };
    switch (icon) {
    case ToolIcon::Play:
        dl->AddTriangleFilled(pt(-0.55f, -0.8f), pt(-0.55f, 0.8f), pt(0.8f, 0.0f), col);
        break;
    case ToolIcon::Pause:
        dl->AddRectFilled(pt(-0.6f, -0.8f), pt(-0.15f, 0.8f), col);
        dl->AddRectFilled(pt(0.15f, -0.8f), pt(0.6f, 0.8f), col);
        break;
    case ToolIcon::Stop:
        dl->AddRectFilled(pt(-0.7f, -0.7f), pt(0.7f, 0.7f), col);
        break;
    case ToolIcon::Select: {
        ImVec2 arrow[3] = {pt(-0.7f, -0.7f), pt(0.15f, -0.05f), pt(-0.15f, 0.25f)};
        dl->AddConvexPolyFilled(arrow, 3, col);
        dl->AddLine(pt(-0.1f, 0.2f), pt(0.5f, 0.75f), col, 2.5f);
        break;
    }
    case ToolIcon::Move:
        dl->AddLine(pt(0.0f, -0.85f), pt(0.0f, 0.85f), col, 1.8f);
        dl->AddLine(pt(-0.85f, 0.0f), pt(0.85f, 0.0f), col, 1.8f);
        dl->AddTriangleFilled(pt(0.0f, -1.0f), pt(-0.28f, -0.55f), pt(0.28f, -0.55f), col);
        dl->AddTriangleFilled(pt(0.0f, 1.0f), pt(-0.28f, 0.55f), pt(0.28f, 0.55f), col);
        dl->AddTriangleFilled(pt(-1.0f, 0.0f), pt(-0.55f, -0.28f), pt(-0.55f, 0.28f), col);
        dl->AddTriangleFilled(pt(1.0f, 0.0f), pt(0.55f, -0.28f), pt(0.55f, 0.28f), col);
        break;
    case ToolIcon::Rotate:
        dl->PathArcTo(c, r * 0.85f, -2.7f, 1.4f, 24);
        dl->PathStroke(col, ImDrawFlags_None, 1.8f);
        dl->AddTriangleFilled(pt(0.95f, -0.55f), pt(0.35f, -0.5f), pt(0.9f, 0.15f), col);
        break;
    case ToolIcon::Scale:
        dl->AddLine(pt(-0.7f, 0.7f), pt(0.7f, -0.7f), col, 1.8f);
        dl->AddRectFilled(pt(-0.95f, 0.45f), pt(-0.45f, 0.95f), col);
        dl->AddRect(pt(0.45f, -0.95f), pt(0.95f, -0.45f), col, 0.0f, 0, 1.8f);
        break;
    case ToolIcon::Collider: {
        dl->AddRect(pt(-0.85f, -0.45f), pt(0.35f, 0.75f), col, 0.0f, 0, 1.5f);
        dl->AddRect(pt(-0.35f, -0.75f), pt(0.85f, 0.45f), col, 0.0f, 0, 1.5f);
        dl->AddLine(pt(-0.85f, -0.45f), pt(-0.35f, -0.75f), col, 1.5f);
        dl->AddLine(pt(0.35f, -0.45f), pt(0.85f, -0.75f), col, 1.5f);
        dl->AddLine(pt(-0.85f, 0.75f), pt(-0.35f, 0.45f), col, 1.5f);
        dl->AddLine(pt(0.35f, 0.75f), pt(0.85f, 0.45f), col, 1.5f);
        break;
    }
    case ToolIcon::NewEntity:
        dl->AddRect(pt(-0.8f, -0.8f), pt(0.8f, 0.8f), col, 2.5f, 0, 1.6f);
        dl->AddLine(pt(0.0f, -0.4f), pt(0.0f, 0.4f), col, 1.6f);
        dl->AddLine(pt(-0.4f, 0.0f), pt(0.4f, 0.0f), col, 1.6f);
        break;
    case ToolIcon::Primitive: {
        ImVec2 hexagon[6] = {pt(0.0f, -0.95f), pt(0.85f, -0.475f), pt(0.85f, 0.475f),
                             pt(0.0f, 0.95f),  pt(-0.85f, 0.475f), pt(-0.85f, -0.475f)};
        dl->AddPolyline(hexagon, 6, col, ImDrawFlags_Closed, 1.4f);
        dl->AddLine(pt(0.0f, -0.95f), pt(0.0f, 0.0f), col, 1.4f);
        dl->AddLine(pt(0.0f, 0.0f), pt(0.85f, 0.475f), col, 1.4f);
        dl->AddLine(pt(0.0f, 0.0f), pt(-0.85f, 0.475f), col, 1.4f);
        break;
    }
    }
}

/// @brief A 22px icon button for the toolbar - `active` gets a filled bg,
///        hover a lighter one; a disabled one is dimmed and inert
bool toolButton(const char* id, ToolIcon icon, bool active, bool enabled, const char* tooltip) {
    constexpr float ceButton = 22.0f;
    ImVec2 topLeft = ImGui::GetCursorScreenPos();
    bool clicked = false;
    ImGui::BeginDisabled(not enabled);
    clicked = ImGui::InvisibleButton(id, ImVec2(ceButton, ceButton));
    ImGui::EndDisabled();
    bool hovered = enabled && ImGui::IsItemHovered();
    if (hovered && tooltip) ImGui::SetTooltip("%s", tooltip);

    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 bottomRight(topLeft.x + ceButton, topLeft.y + ceButton);
    if (active)
        dl->AddRectFilled(topLeft, bottomRight, ImGui::GetColorU32(ImGuiCol_ButtonActive), 3.0f);
    else if (hovered)
        dl->AddRectFilled(topLeft, bottomRight, ImGui::GetColorU32(ImGuiCol_ButtonHovered), 3.0f);

    ImU32 glyphColor = enabled ? IM_COL32(230, 230, 230, 255) : IM_COL32(120, 120, 120, 255);
    drawToolGlyph(dl, ImVec2(topLeft.x + ceButton * 0.5f, topLeft.y + ceButton * 0.5f), ceButton * 0.34f, icon,
                  glyphColor);
    return clicked;
}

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
    ImGui::DockBuilderDockWindow("Code Editor", center); // sibling tab alongside Viewport

    ImGui::DockBuilderFinish(dockspaceId);
}

} // namespace

namespace Aello::Edit {

ChromeLayer::ChromeLayer(ResourceManager& resourceManager, IRenderer& renderer, SceneViewportLayer& sceneViewport,
                         Aello::GUI::AssetPreviewLayer& previewLayer, Aello::GUI::ImGuiLayer& imguiLayer)
    : mResourceManager(resourceManager), mSceneViewport(sceneViewport), mPreviewLayer(previewLayer),
      mResourceBrowser(resourceManager, renderer), mWorlds(resourceManager) {
    registerComponentDraws();

    mSettings.load();
    mResourceBrowser.setShowDefaults(mSettings.showResourceDefaults);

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

    mMaterialEditor.setup(resourceManager, renderer, previewLayer);
    mResourceBrowser.setOnMaterialSelected([this](std::shared_ptr<IMaterialAsset> material) {
        mMaterialEditor.select(std::move(material));
        mLeftPanelMode = LeftPanelMode::Material;
    });
    mMaterialEditor.setOnShaderChosen([this](const std::filesystem::path& path) {
        mCodeEditor.openShaderFromCompiledPath(path);
    });
    mMaterialEditor.setOnEditCurrentShaderRequested([this](const std::filesystem::path& path) {
        mCodeEditor.openShaderFromCompiledPath(path);
    });
    mMaterialEditor.setOnSaved([this](std::filesystem::path path) {
        mResourceBrowser.refresh();
        mSceneViewport.notifyAssetChanged(path);
    });
    mResourceBrowser.setOnShaderSelected([this](std::filesystem::path path) {
        mCodeEditor.openShader(path);
    });
    mResourceBrowser.setOnScriptSelected([this](std::filesystem::path path) {
        mCodeEditor.openScript(path);
    });
#if defined(AELLO_EDIT_HAS_SCRIPTING) && defined(AELLO_SCRIPT_HAS_MANAGED)
    mCodeEditor.setOnScriptBuildRequested([this](std::filesystem::path /*path*/) {
        return rebuildScripts();
    });
    mResourceBrowser.setOnNewScriptRequested([this](std::string className) {
        std::filesystem::path dir = mResourceManager.getBaseDirectory();
        std::filesystem::path scriptsDir = dir / "scripts";
        try {
            Script::ScriptScaffold::ensureProject(scriptsDir);
            std::filesystem::path path = Script::ScriptScaffold::createScript(scriptsDir, className);
            loadProjectScripts(dir);
            mResourceBrowser.refresh();
            mCodeEditor.openScript(path);
        } catch (const std::exception& e) {
            AELLO_LOG_ERROR("ChromeLayer", "Failed to create script '{}': {}", className, e.what());
        }
    });
#endif
    mResourceBrowser.setOnPlaceEntityRequested([this](std::filesystem::path path) {
        mPendingPrefabPlacement = std::move(path);
    });

    mResourceBrowser.setOnPlaceEmitterRequested([this](std::filesystem::path path) {
        if (not mSceneViewport.hasWorldOpen()) return;
        std::string ref = ProjectLayout::canonicalAssetRef(path, mResourceBrowser.getProjectDirectory());
        mSceneViewport.select(mSceneViewport.addParticleEntity(ref, path.stem().string()));
        mLeftPanelMode = LeftPanelMode::Entity;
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
    mResourceBrowser.setOnModelImported([this](std::string meshRef) {
        if (not mSceneViewport.hasWorldOpen()) return;
        std::string name = meshRef;
        if (auto dot = name.rfind('.'); dot != std::string::npos) name = name.substr(dot + 1);
        mSceneViewport.select(mSceneViewport.addMeshEntity(meshRef, name));
        mResourceBrowser.refresh();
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
        if (ImGui::BeginMenu("Open Recent", not mSettings.recentProjects.empty())) {
            for (const std::filesystem::path& dir : mSettings.recentProjects) {
                if (not std::filesystem::is_directory(dir)) continue; // moved/deleted since, skip (don't prune yet)
                if (ImGui::MenuItem(dir.string().c_str())) openProject(dir);
            }
            ImGui::EndMenu();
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
        if (ImGui::MenuItem("Save World", "Ctrl+S", false, mSceneViewport.hasWorldOpen() && mSceneViewport.isDirty()))
            mSceneViewport.save();
        ImGui::Separator();
        ImGui::MenuItem("Open Log", nullptr, &mLogPanelOpen);
        if (ImGui::MenuItem("Settings...")) mSettingsModalRequested = true;
        ImGui::EndMenu();
    }

    ImGui::EndMenuBar();
}

void ChromeLayer::drawToolbar() {
    using PlayState = SceneViewportLayer::PlayState;
    using GizmoMode = SceneViewportLayer::GizmoMode;

    ImGui::BeginChild("Toolbar", ImVec2(0.0f, 28.0f), false, ImGuiWindowFlags_NoScrollbar);
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 3.0f);

    const bool worldOpen = mSceneViewport.hasWorldOpen();
    const PlayState state = mSceneViewport.getPlayState();

    const bool playing = state == PlayState::Playing;
    if (toolButton("##playpause", playing ? ToolIcon::Pause : ToolIcon::Play, playing, worldOpen,
                   playing ? "Pause" : "Play")) {
        if (playing)
            mSceneViewport.pause();
        else
            mSceneViewport.play();
    }
    ImGui::SameLine(0.0f, 3.0f);
    if (toolButton("##stop", ToolIcon::Stop, false, worldOpen && state != PlayState::Stopped, "Stop"))
        mSceneViewport.stop();

    ImGui::SameLine(0.0f, 16.0f);

    const GizmoMode gizmo = mSceneViewport.getGizmoMode();
    const bool canEdit = worldOpen && not mSceneViewport.isPlaying();
    auto modeButton = [&](const char* id, ToolIcon icon, GizmoMode mode, const char* tip) {
        if (toolButton(id, icon, gizmo == mode, canEdit, tip)) mSceneViewport.setGizmoMode(mode);
        ImGui::SameLine(0.0f, 3.0f);
    };
    modeButton("##select", ToolIcon::Select, GizmoMode::None, "Select");
    modeButton("##move", ToolIcon::Move, GizmoMode::Translate, "Move");
    modeButton("##rotate", ToolIcon::Rotate, GizmoMode::Rotate, "Rotate");
    modeButton("##scale", ToolIcon::Scale, GizmoMode::Scale, "Scale");
    modeButton("##collider", ToolIcon::Collider, GizmoMode::Collider, "Edit Collider");

    ImGui::SameLine(0.0f, 13.0f);
    if (toolButton("##newentity", ToolIcon::NewEntity, false, worldOpen, "New Entity")) {
        mSceneViewport.select(mSceneViewport.createEntity("Entity"));
        mLeftPanelMode = LeftPanelMode::Entity;
    }
    ImGui::SameLine(0.0f, 3.0f);
    if (toolButton("##primitive", ToolIcon::Primitive, false, worldOpen, "Add Primitive"))
        ImGui::OpenPopup("AddPrimitivePopup");
    if (ImGui::BeginPopup("AddPrimitivePopup")) {
        auto spawn = [this](PrimitiveKind kind, PlaneAxis axis = PlaneAxis::XZ) {
            mSceneViewport.select(mSceneViewport.addPrimitive(kind, axis));
            mResourceBrowser.refresh();
            mLeftPanelMode = LeftPanelMode::Entity;
        };
        if (ImGui::BeginMenu("Plane")) {
            if (ImGui::MenuItem("XZ (floor)")) spawn(PrimitiveKind::Plane, PlaneAxis::XZ);
            if (ImGui::MenuItem("XY")) spawn(PrimitiveKind::Plane, PlaneAxis::XY);
            if (ImGui::MenuItem("YZ")) spawn(PrimitiveKind::Plane, PlaneAxis::YZ);
            ImGui::EndMenu();
        }
        if (ImGui::MenuItem("Cube")) spawn(PrimitiveKind::Cube);
        if (ImGui::MenuItem("Sphere")) spawn(PrimitiveKind::Sphere);
        ImGui::EndPopup();
    }
    ImGui::NewLine();

    ImGui::EndChild();
    ImGui::Separator();
}

void ChromeLayer::openProject(const std::filesystem::path& dir) {
    mProjectDir = dir;
    mResourceManager.setBaseDirectory(dir);
    mResourceBrowser.openProjectDirectory(dir);
    mWorlds.setProjectDirectory(dir);
    mCodeEditor.setProjectDirectory(dir);
    mMaterialEditor.setProjectDirectory(dir);
    mAtlasEditor.setProjectDirectory(dir);
    setComponentDrawProjectDirectory(dir);
    loadProjectScripts(dir);

    ProjectMetadataIO::ensureAndTouch(dir);
    mSettings.noteProjectOpened(dir);

    std::filesystem::path iniDir = dir / ".aello";
    std::error_code ec;
    std::filesystem::create_directories(iniDir, ec);
    mImguiIniPath = (iniDir / "imgui.ini").string();
    ImGui::GetIO().IniFilename = mImguiIniPath.c_str();
    ImGui::LoadIniSettingsFromDisk(mImguiIniPath.c_str());
}

void ChromeLayer::loadProjectScripts(const std::filesystem::path& dir) {
#if defined(AELLO_EDIT_HAS_SCRIPTING) && defined(AELLO_SCRIPT_HAS_MANAGED)
    std::string error = tryLoadProjectScripts(dir);
    if (not error.empty()) AELLO_LOG_ERROR("ChromeLayer", "Project scripts failed to load: {}", error);
#else
    (void)dir;
#endif
}

#if defined(AELLO_EDIT_HAS_SCRIPTING) && defined(AELLO_SCRIPT_HAS_MANAGED)
std::string ChromeLayer::tryLoadProjectScripts(const std::filesystem::path& dir) {
    std::filesystem::path scriptsDir = dir / "scripts";
    if (not std::filesystem::is_directory(scriptsDir)) {
        return "No 'scripts' directory found under " + dir.string() +
               ". Use Resources > Scripts > + New Script to create one.";
    }

    std::filesystem::path csproj;
    for (const auto& entry : std::filesystem::directory_iterator(scriptsDir)) {
        if (entry.is_regular_file() && entry.path().extension() == ".csproj") {
            csproj = entry.path();
            break;
        }
    }
    if (csproj.empty()) {
        return "No scripts/*.csproj found under " + scriptsDir.string() +
               ". Use Resources > Scripts > + New Script to create one.";
    }

    try {
        mScriptAsset = mResourceManager.loadAnyAs<Aello::Script::IScriptAsset>(csproj);
        mSceneViewport.setScriptAsset(mScriptAsset);
        AELLO_LOG_INFO("ChromeLayer", "Built project scripts: {}", csproj.string());
        return {};
    } catch (const std::exception& e) {
        return std::string("dotnet build failed:\n") + e.what();
    }
}

CodeBuildResult ChromeLayer::rebuildScripts() {
    if (not mScriptAsset) {
        std::string error = tryLoadProjectScripts(mProjectDir);
        if (not error.empty()) return {false, error};
    }

    try {
        mScriptAsset->reload();
        mSceneViewport.setScriptAsset(mScriptAsset);
        return {true, "Build succeeded. Press Play to run the updated scripts."};
    } catch (const std::exception& e) {
        return {false, e.what()};
    }
}
#endif

void ChromeLayer::drawSettingsModal() {
    if (mSettingsModalRequested) {
        ImGui::OpenPopup("Settings");
        mSettingsModalRequested = false;
    }

    ImGui::SetNextWindowSize(ImVec2(420.0f, 240.0f), ImGuiCond_Appearing);
    if (not ImGui::BeginPopupModal("Settings", nullptr, ImGuiWindowFlags_NoResize)) return;

    if (ImGui::BeginTabBar("SettingsTabs")) {
        if (ImGui::BeginTabItem("Resource Manager")) {
            if (ImGui::Checkbox("Show default assets", &mSettings.showResourceDefaults)) {
                mSettings.save();
                mResourceBrowser.setShowDefaults(mSettings.showResourceDefaults);
            }
            ImGui::TextWrapped("Includes the editor's own auto-generated defaults (Add Primitive meshes/material, "
                               "unedited boilerplate shaders) in the Resources browser.");
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }

    ImGui::Separator();
    if (ImGui::Button("Close")) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

void ChromeLayer::createProjectScaffold(const std::filesystem::path& dir) {
    for (std::string_view sub : ProjectLayout::ceScaffoldDirs) {
        std::filesystem::create_directories(dir / sub);
    }
}

void ChromeLayer::onRender(IRenderer& renderer) {
    ImGuizmo::BeginFrame(); // must run right after ImGui's NewFrame, before any window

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

    if (mSceneViewport.hasWorldOpen() && mSceneViewport.isDirty() && not ImGui::GetIO().WantTextInput &&
        ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_S))
        mSceneViewport.save();

    FileDialog::draw();
    ShaderPickerModal::draw();
    AudioPickerModal::draw();
    MaterialPickerModal::draw();
    MeshPickerModal::draw();
    ParticleEmitterPickerModal::draw();
    ScriptPickerModal::draw();
    TexturePickerModal::draw();
    mAtlasEditor.draw();
    mLog.draw(mLogPanelOpen);
    drawSettingsModal();

    mPreviewLayer.setActive(mLeftPanelMode == LeftPanelMode::Material && mMaterialEditor.hasSelection());

    ImGuiID dockspaceId = ImGui::GetID("AelloEditDockspace");
    if (not ImGui::DockBuilderGetNode(dockspaceId)) buildDefaultDockLayout(dockspaceId);
    ImGui::DockSpace(dockspaceId);

    ImGui::End();

    mResourceBrowser.draw();
    mScene.draw();
    mWorlds.draw();
    mViewport.draw();
    mCodeEditor.draw(renderer);

    ImGui::Begin("Inspector");
    switch (mLeftPanelMode) {
    case LeftPanelMode::Entity:
        mInspector.drawContent();
        break;
    case LeftPanelMode::Material:
        mMaterialEditor.drawContent();
        break;
    }
    ImGui::End();
}

void ChromeLayer::onUpdate(float /*deltaTime*/, IRenderer& renderer) {
    if (mPendingPrefabPlacement) {
        std::filesystem::path path = std::move(*mPendingPrefabPlacement);
        mPendingPrefabPlacement.reset();
        std::string prefabRef = ProjectLayout::canonicalAssetRef(path, mResourceBrowser.getProjectDirectory());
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
