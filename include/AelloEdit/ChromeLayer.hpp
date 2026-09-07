/**
 * @file ChromeLayer.hpp
 * @author Shodan
 * @brief Hosts AelloEdit's editor shell - dockspace, menu bar, toolbar, and panels
 * @version 0.2
 * @date 2026-08-23
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include "AelloEdit/EditorSettings.hpp"
#include "AelloEdit/Panels/AtlasEditorPanel.hpp"
#include "AelloEdit/Panels/InspectorPanel.hpp"
#include "AelloEdit/Panels/LogPanel.hpp"
#include "AelloEdit/Panels/MaterialEditorPanel.hpp"
#include "AelloEdit/Panels/CodeEditorPanel.hpp"
#include "AelloEdit/Panels/ResourceBrowserPanel.hpp"
#include "AelloEdit/Panels/ScenePanel.hpp"
#include "AelloEdit/Panels/ViewportPanel.hpp"
#include "AelloEdit/Panels/WorldsPanel.hpp"
#include "AelloEdit/ProjectMetadata.hpp"
#include "AelloEdit/SceneViewportLayer.hpp"

#include <Aello/Renderer/ILayer.hpp>
#include <Aello/Resource/Resource_fwd.hpp>

#include <filesystem>
#include <memory>
#include <optional>

#if defined(AELLO_EDIT_HAS_SCRIPTING) && defined(AELLO_SCRIPT_HAS_MANAGED)
namespace Aello::Script {
class IScriptAsset;
}
#endif

namespace Aello::GUI {

class ImGuiLayer;
class AssetPreviewLayer;

} // namespace Aello::GUI

namespace Aello::Edit {

/// @brief Entity or material panel mode.
enum class LeftPanelMode { Entity, Material };

class ChromeLayer : public ILayer {
private:
    ResourceManager& mResourceManager;
    SceneViewportLayer& mSceneViewport;           ///< Scene data provider
    Aello::GUI::AssetPreviewLayer& mPreviewLayer; ///< Material editor preview
    ResourceBrowserPanel mResourceBrowser;
    WorldsPanel mWorlds;
    InspectorPanel mInspector;
    ScenePanel mScene;
    ViewportPanel mViewport;
    MaterialEditorPanel mMaterialEditor;
    CodeEditorPanel mCodeEditor;
    AtlasEditorPanel mAtlasEditor;
    LogPanel mLog;

    LeftPanelMode mLeftPanelMode = LeftPanelMode::Entity;

    EditorSettings mSettings;
    bool mSettingsModalRequested = false;
    /// @brief Log panel open state
    bool mLogPanelOpen = false;

    /// @brief Path to the project's imgui.ini file
    std::string mImguiIniPath;

    /// @brief Open project root directory
    std::filesystem::path mProjectDir;

    /// @brief Draw the Settings modal with a tab bar.
    /// @note Settings apply immediately upon change.
    void drawSettingsModal();

#if defined(AELLO_EDIT_HAS_SCRIPTING) && defined(AELLO_SCRIPT_HAS_MANAGED)
    /// @brief Loaded C# script assembly from the project
    std::shared_ptr<Script::IScriptAsset> mScriptAsset;

    /// @brief Rebuild the script assembly and reload it.
    /// @details Runs dotnet build. Retries tryLoadProjectScripts() if the build
    ///          fails, to show the most recent error.
    /// @note Hot-reload replaces the AssemblyLoadContext immediately but does
    ///       not swap already-running behaviors mid-Play.
    /// @return Build success status and the dotnet build log.
    CodeBuildResult rebuildScripts();

    /// @brief Find and build the project's C# script assembly.
    /// @param dir The project root directory
    /// @return Empty string on success, or a failure reason.
    std::string tryLoadProjectScripts(const std::filesystem::path& dir);
#endif

    /// @brief A "Place in Scene" request, applied at the next onUpdate() since
    ///        SceneViewportLayer::placePrefab() needs an IRenderer& this
    ///        layer's own onRender() (where the context menu click fires from)
    ///        doesn't retain a reference to outside that one call
    std::optional<std::filesystem::path> mPendingPrefabPlacement;

    void drawMenuBar();
    void drawToolbar();

    /// @brief Open a project directory.
    /// @details Creates ProjectMetadata on first open. Saves the directory in
    ///          recent projects. Loads project-specific dock/panel layout from
    ///          dir/.aello/imgui.ini.
    void openProject(const std::filesystem::path& dir);

    /// @brief Load and activate the project's script assembly.
    /// @param dir The project root directory
    void loadProjectScripts(const std::filesystem::path& dir);

    /// @brief Create the standard project subdirectories.
    /// @param dir The project root directory
    static void createProjectScaffold(const std::filesystem::path& dir);

public:
    /// @param resourceManager Loads files from File > Open. Must outlive this
    ///                        layer.
    /// @param renderer Must outlive this layer.
    /// @param sceneViewport Provides scene data to panels. Must outlive this
    ///                      layer.
    /// @param imguiLayer Provides font data to ViewportPanel. Must outlive this
    ///                   layer.
    /// @param previewLayer Provides material preview rendering. Must outlive
    ///                     this layer.
    ChromeLayer(ResourceManager& resourceManager, IRenderer& renderer, SceneViewportLayer& sceneViewport,
                Aello::GUI::AssetPreviewLayer& previewLayer, Aello::GUI::ImGuiLayer& imguiLayer);

    void onAttach(IRenderer& renderer) override;
    void onDetach() override;
    void onRender(IRenderer& renderer) override;
    void onUpdate(float deltaTime, IRenderer& renderer) override;

    /// @brief Refresh the Resources panel when an asset reloads.
    /// @return False to allow other layers to process the event
    bool onAssetReloaded(const AssetReloadedEvent& event) override;
};

} // namespace Aello::Edit
