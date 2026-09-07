/**
 * @file ScenePanel.hpp
 * @author Shodan
 * @brief Dockable panel showing the current scene's entity hierarchy
 * @version 0.1
 * @date 2026-08-29
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include <Aello/Core/Id.hpp>
#include <Aello/ECS/Entity.hpp>

#include <array>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace Aello::Edit {

class SceneViewportLayer;

/// @brief Flat list of the scene's live entities.
/// @ingroup cpp_api
class ScenePanel {
private:
    SceneViewportLayer* mScene = nullptr; ///< Non-owning

    /// @brief Fired whenever an entity row is selected
    std::function<void()> mOnEntitySelected;

    /// Fired by the "To Prefab" button.
    std::function<void(Entity)> mOnConvertToPrefab;

    /// @name World-metadata edit buffers
    ///@{
    std::array<char, 256> mWorldNameBuf{};
    std::array<char, 128> mNewConstantKeyBuf{};
    std::vector<std::pair<std::string, std::array<char, 256>>> mConstantRows;
    ///@}

    /// @brief Draw the "World" section.
    void drawWorldSection();

public:
    /// @param scene The scene whose entities will be listed.
    /// @note The scene must outlive this panel.
    void setScene(SceneViewportLayer* scene) {
        mScene = scene;
    }

    /// @brief Set the callback fired whenever an entity is selected - wired by
    ///        ChromeLayer to switch its shared left-side panel back to Entity
    ///        mode (see ChromeLayer's own doc comment)
    /// @note This callback is called whenever an entity is selected in the panel.
    void setOnEntitySelected(std::function<void()> callback) {
        mOnEntitySelected = std::move(callback);
    }

    /// @brief Set the callback fired by the "To Prefab" button
    /// @param callback Takes the entity whose placement to convert
    void setOnConvertToPrefab(std::function<void(Entity)> callback) {
        mOnConvertToPrefab = std::move(callback);
    }

    /// @brief Draw the panel
    void draw();
};

} // namespace Aello::Edit
