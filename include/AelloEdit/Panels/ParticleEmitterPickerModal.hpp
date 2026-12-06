/**
 * @file ParticleEmitterPickerModal.hpp
 * @author Shodan
 * @brief Modal to pick particle emitters or type paths.
 * @version 0.1
 * @date 2026-12-06
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include <filesystem>
#include <functional>
#include <string>

namespace Aello::Edit::ParticleEmitterPickerModal {

/// @brief Called with the reference of the chosen emitter
using Callback = std::function<void(std::string)>;

/// @brief Queue opening the picker.
/// @note Only one picker can be pending at a time.
/// @param projectEmittersDir The particle_emitters/ directory of the open project.
/// @param currentValue The current value of the field, pre-filled in the manual entry field.
/// @param callback Fired once on pick or confirm (never on cancel).
void request(const std::filesystem::path& projectEmittersDir, const std::string& currentValue, Callback callback);

/// @brief Draw the modal if it's open
void draw();

} // namespace Aello::Edit::ParticleEmitterPickerModal
