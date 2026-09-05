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

/// @brief Draws AelloEdit's editor shell every frame: a full-viewport dockspace
///        (a shared "Inspector" window on the left, Scene+Worlds as sibling
///        tabs on the right, Resources at the bottom, Viewport + Code Editor as
///        sibling tabs in the center; this is the default layout only, the
///        user can redock any window afterward, and ImGui's own imgui.ini
///        persists whatever they end up with across runs, per-project since
///        openProject() (see its own doc comment)), a menu bar
///        (File > New Project/Open Project Folder/Open Recent/Open World or
///        Entity, Edit > Save World/Settings), and a thin top toolbar strip.
/// @note Must be pushed before Aello::GUI::ImGuiLayer; it finalizes and
///       submits the ImGui frame and must render last.
/// @note Every File menu action that picks a filesystem location goes through
///       FileDialog rather than an ImGui text-input popup, see that header's
///       own doc comment.
/// @note The left-side "Inspector" window is shared by InspectorPanel and
///       MaterialEditorPanel rather than two separate permanently-docked
///       tabs: only one is ever relevant at a time (whatever was most
///       recently selected), and a tab that's just sitting there showing
///       "nothing selected" adds clutter without adding function.
///       mLeftPanelMode tracks which one currently owns the window, flipped
///       by whichever selection callback fires most recently. Shader and
///       script editing instead live in CodeEditorPanel, a real code editor
///       docked as a tab beside the Viewport.
/// @ingroup cpp_api
enum class LeftPanelMode { Entity, Material };

class ChromeLayer : public ILayer {
private:
    ResourceManager& mResourceManager;
    SceneViewportLayer& mSceneViewport;           ///< Non-owning - pushed as its own layer, see main.cpp
    Aello::GUI::AssetPreviewLayer& mPreviewLayer; ///< Material editor's preview - pushed in main.cpp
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
    /// @brief Bound to both the Edit > Open Log menu item's checkmark and the
    ///        Log window's own close button
    bool mLogPanelOpen = false;

    /// @brief Backing storage for the current project's `.aello/imgui.ini`
    ///        path. ImGuiIO::IniFilename is a non-owning `const char*`, so
    ///        this has to outlive it (see openProject())
    std::string mImguiIniPath;

    /// @brief The currently open project's root directory, empty if none is open
    std::filesystem::path mProjectDir;

    /// @brief Draw the Edit > Settings... modal: a tab bar, one tab per settings
    ///        group, today just "Resource Manager"
    /// @note Saves and applies immediately on any change.
    void drawSettingsModal();

#if defined(AELLO_EDIT_HAS_SCRIPTING) && defined(AELLO_SCRIPT_HAS_MANAGED)
    /// @brief The open project's built C# script assembly (a `.csproj` under
    ///        `scripts/`), kept so the Code Editor's Build button can reload it
    std::shared_ptr<Script::IScriptAsset> mScriptAsset;

    /// @brief Rebuild mScriptAsset (runs `dotnet build`) and re-hand it to the
    ///        viewport backend
    /// @details Self-healing: if mScriptAsset is still null (e.g. the
    ///          project-open-time build failed, or scripts/ didn't exist yet
    ///          at that point), this retries via tryLoadProjectScripts()
    ///          before giving up, so the failure reason the user sees is
    ///          today's real one, not a stale "no project open" message.
    /// @note The rebuilt assembly loads fresh (a new collectible
    ///       AssemblyLoadContext, replacing the old one) immediately, not
    ///       deferred to the next Play; see ManagedScriptBackend::setScriptAsset().
    ///       Running behaviors are still not hot-swapped mid-Play though: an
    ///       already-live instance keeps running the old code until its
    ///       entity's script is reassigned or Play restarts.
    /// @return Whether the build succeeded, plus its `dotnet build` log
    CodeBuildResult rebuildScripts();

    /// @brief Find dir/scripts/*.csproj and (re)build it into mScriptAsset
    /// @param dir The project root to look under
    /// @return Empty on success, a human-readable failure reason otherwise
    std::string tryLoadProjectScripts(const std::filesystem::path& dir);
#endif

    /// @brief A "Place in Scene" request, applied at the next onUpdate() since
    ///        SceneViewportLayer::placePrefab() needs an IRenderer& this
    ///        layer's own onRender() (where the context menu click fires from)
    ///        doesn't retain a reference to outside that one call
    std::optional<std::filesystem::path> mPendingPrefabPlacement;

    void drawMenuBar();
    void drawToolbar();

    /// @brief Open `dir` as the current project: shared tail end of New
    ///        Project, Open Project Folder, and Open Recent
    /// @details Also: ensures/touches `dir`'s ProjectMetadata (creating
    ///          `<name>.aello.xml` on first open), records `dir` in
    ///          EditorSettings::recentProjects, and points ImGui's own
    ///          `imgui.ini` at `dir/.aello/imgui.ini` (loading it immediately)
    ///          so each project keeps its own dock/panel layout.
    void openProject(const std::filesystem::path& dir);

    /// @brief Build `dir/scripts/*.csproj` (if present) via IScriptAsset and hand
    ///        it to the viewport's C# script backend - a no-op without the CoreCLR
    ///        backend compiled in
    /// @param dir The project root
    void loadProjectScripts(const std::filesystem::path& dir);

    /// @brief Create the conventional subdirectories ResourceBrowserPanel/
    ///        WorldsPanel discovery walks (see ProjectLayout::ceScaffoldDirs),
    ///        so a brand-new project directory is immediately browsable; a
    ///        no-op for any that already exist
    /// @param dir The new project's root directory
    static void createProjectScaffold(const std::filesystem::path& dir);

public:
    /// @param resourceManager Passed through to ResourceBrowserPanel, and used to load a
    ///                        world/entity file chosen via File > Open - must outlive
    ///                        this layer
    /// @param renderer Passed through to ResourceBrowserPanel - must outlive this layer
    /// @param sceneViewport The scene layer Scene/Inspector/Viewport panels read
    ///                      from and write edits through - must outlive this
    ///                      layer (pushed as its own Application layer in
    ///                      main.cpp, before this one)
    /// @param imguiLayer Forwarded to ViewportPanel for its gizmo axis-name
    ///                   labels - see ViewportPanel::setImGuiLayer()'s own doc
    ///                   comment on why a live reference, not a font pointer,
    ///                   is what gets passed at this (construction) time
    /// @param previewLayer The offscreen preview layer the Material editor drives
    ///                     - pushed in main.cpp, must outlive this layer
    ChromeLayer(ResourceManager& resourceManager, IRenderer& renderer, SceneViewportLayer& sceneViewport,
                Aello::GUI::AssetPreviewLayer& previewLayer, Aello::GUI::ImGuiLayer& imguiLayer);

    void onAttach(IRenderer& renderer) override;
    void onDetach() override;
    void onRender(IRenderer& renderer) override;
    void onUpdate(float deltaTime, IRenderer& renderer) override;

    /// @brief Refreshes the Resources panel so an asset edited on disk (outside
    ///        AelloEdit) while already loaded shows up-to-date without a manual
    ///        Refresh click - see ResourceBrowserPanel's own doc comment on why
    ///        this, not ResourceManager::setEventCallback(), is the correct hook
    /// @return False - doesn't consume the event, other layers may want it too
    bool onAssetReloaded(const AssetReloadedEvent& event) override;
};

} // namespace Aello::Edit
