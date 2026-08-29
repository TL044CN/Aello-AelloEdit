/**
 * @file InspectorPanel.hpp
 * @author Shodan
 * @brief Reflection-driven property editor for the selected scene entity,
 *        embedded in ChromeLayer's unified left-side property panel
 * @version 0.2
 * @date 2026-08-29
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

namespace Aello::Edit {

class SceneViewportLayer;

/// @brief Reflection-driven property editor for the SceneViewportLayer's
///        currently selected entity - one CollapsingHeader per Transform (if
///        present) plus every Aello::ComponentRegistry-registered component
///        the entity currently carries (any number/combination - lights,
///        Sprite, physics, ...), each field drawn generically via
///        AelloEdit::drawComponentInspector() (ComponentInspectorDraw.hpp).
///        "Add Component"/"Remove" are driven the same way, by enumerating
///        Aello::ComponentRegistry cross-referenced against AelloEdit's own
///        ComponentDrawRegistry - see that header's own doc comment for why
///        two separate registries. RenderableRef gets a hand-written,
///        read-only row instead - it holds shared_ptr<IRenderable>/
///        shared_ptr<IPipeline>, not reflectable field values, and
///        reassigning a mesh/material live is a known gap (see AelloEdit's
///        own plan's open question #2) needing new engine surface this panel
///        doesn't have yet.
/// @details Has no ImGui::Begin()/End() of its own - drawContent() draws
///          directly into whatever window is already open. ChromeLayer hosts
///          it inside the same "Inspector" window MaterialEditorPanel/
///          ShaderEditorPanel share, switching between the three by what's
///          currently selected (see ChromeLayer's own doc comment).
class InspectorPanel {
private:
    SceneViewportLayer* mScene = nullptr; ///< Non-owning - set via setScene()

public:
    /// @param scene The scene to inspect the selected entity of - must outlive
    ///              this panel, or be re-set via another setScene() call first
    void setScene(SceneViewportLayer* scene) {
        mScene = scene;
    }

    /// @brief Draw this panel's content into the currently-open ImGui window -
    ///        call once per frame, only while ChromeLayer's left-panel mode is
    ///        Entity (see this class's own doc comment)
    void drawContent();
};

} // namespace Aello::Edit
