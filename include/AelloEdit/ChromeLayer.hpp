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

#include "AelloEdit/Panels/AtlasEditorPanel.hpp"
#include "AelloEdit/Panels/InspectorPanel.hpp"
#include "AelloEdit/Panels/MaterialEditorPanel.hpp"
#include "AelloEdit/Panels/ResourceBrowserPanel.hpp"
#include "AelloEdit/Panels/ScenePanel.hpp"
#include "AelloEdit/Panels/ShaderEditorPanel.hpp"
#include "AelloEdit/Panels/ViewportPanel.hpp"
#include "AelloEdit/Panels/WorldsPanel.hpp"
#include "AelloEdit/SceneViewportLayer.hpp"

#include <Aello/Renderer/ILayer.hpp>
#include <Aello/Resource/Resource_fwd.hpp>

#include <filesystem>
#include <optional>

namespace Aello::GUI {

class ImGuiLayer;
class AssetPreviewLayer;

} // namespace Aello::GUI

namespace Aello::Edit {

/// @brief Draws AelloEdit's editor shell every frame: a full-viewport dockspace
///        (a single shared "Inspector" window on the left, Scene+Worlds as
///        sibling tabs on the right, Resources at the bottom, Viewport center -
///        the default layout only, the user can redock any window afterward;
///        ImGui's own imgui.ini persists whatever they end up with across
///        runs), a menu bar (File > New Project/Open Project Folder/Open World
///        or Entity, Edit - empty for now), and a thin top toolbar strip
///        reserved for future tool buttons.
/// @details Must be pushed before Aello::GUI::ImGuiLayer - it finalizes/submits
///          the ImGui frame and must render last. Every File menu action that
///          picks a filesystem location goes through FileDialog rather
///          than an ImGui text-input popup - see that header's own doc comment.
///
///          The left-side "Inspector" window is shared by InspectorPanel/
///          MaterialEditorPanel/ShaderEditorPanel rather than three separate
///          permanently-docked tabs: only one of the three is ever relevant at
///          a time (whatever was most recently selected), and a tab that's
///          just sitting there showing "nothing selected" adds clutter without
///          adding function. mLeftPanelMode tracks which one currently owns
///          the window, flipped by whichever selection callback fires most
///          recently (clicking an entity in Scene, a material or shader in
///          Resources, or picking/creating a shader from a material's field).
enum class LeftPanelMode { Entity, Material, Shader };

class ChromeLayer : public ILayer {
private:
    ResourceManager& mResourceManager;
    SceneViewportLayer& mSceneViewport;                  ///< Non-owning - pushed as its own layer, see main.cpp
    Aello::GUI::AssetPreviewLayer& mPreviewLayer;        ///< Material editor's preview - pushed in main.cpp
    Aello::GUI::AssetPreviewLayer& mBrowserPreviewLayer; ///< Resources browser's preview - pushed in main.cpp
    ResourceBrowserPanel mResourceBrowser;
    WorldsPanel mWorlds;
    InspectorPanel mInspector;
    ScenePanel mScene;
    ViewportPanel mViewport;
    MaterialEditorPanel mMaterialEditor;
    ShaderEditorPanel mShaderEditor;
    AtlasEditorPanel mAtlasEditor;

    LeftPanelMode mLeftPanelMode = LeftPanelMode::Entity;

    /// @brief A "Place in Scene" request, applied at the next onUpdate() since
    ///        SceneViewportLayer::placePrefab() needs an IRenderer& this
    ///        layer's own onRender() (where the context menu click fires from)
    ///        doesn't retain a reference to outside that one call
    std::optional<std::filesystem::path> mPendingPrefabPlacement;

    void drawMenuBar();
    void drawToolbar();

    /// @brief Open `dir` as the current project - shared tail end of both New
    ///        Project and Open Project Folder
    void openProject(const std::filesystem::path& dir);

    /// @brief Create the conventional subdirectories ResourceBrowserPanel/
    ///        WorldsPanel discovery walks, plus shaders/ (ShaderEditorPanel's own
    ///        convention - see its own doc comment) - materials/textures/atlases/
    ///        models/entities/fonts/audio/worlds/shaders - so a brand-new project
    ///        directory is immediately browsable - a no-op for any that already exist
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
    /// @param browserPreviewLayer The offscreen preview layer the Resources
    ///                            browser's detail pane drives - both pushed in
    ///                            main.cpp, must outlive this layer
    ChromeLayer(ResourceManager& resourceManager, IRenderer& renderer, SceneViewportLayer& sceneViewport,
                Aello::GUI::AssetPreviewLayer& previewLayer, Aello::GUI::AssetPreviewLayer& browserPreviewLayer,
                Aello::GUI::ImGuiLayer& imguiLayer);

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
