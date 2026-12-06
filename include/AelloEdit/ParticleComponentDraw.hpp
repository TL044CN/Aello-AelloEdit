/**
 * @file ParticleComponentDraw.hpp
 * @author Shodan
 * @brief Inspector draw of ParticleComponent and of its emitter asset
 * @version 0.1
 * @date 2026-12-06
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include <Aello/ECS/Entity.hpp>

namespace Aello::Edit {

class SceneViewportLayer;

/// @brief Draws the component fields and the values of its emitter asset
/// @return True if a component field changed this frame
bool drawParticleComponent(void* component, SceneViewportLayer& scene, Entity entity);

/// @brief Marks the scene dirty after a component field change
void onParticleChanged(SceneViewportLayer& scene, Entity entity);

/// @brief Queues the removal of the emitter after the component is removed
void onParticleRemoved(SceneViewportLayer& scene, Entity entity);

} // namespace Aello::Edit
