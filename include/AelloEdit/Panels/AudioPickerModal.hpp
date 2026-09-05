/**
 * @file AudioPickerModal.hpp
 * @author Shodan
 * @brief A modal picking a sound clip (or typing a raw path/asset ID) for a
 *        component field that references one, e.g. AudioComponent::clip
 * @version 0.1
 * @date 2026-09-05
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include <filesystem>
#include <functional>
#include <string>

namespace Aello::Edit::AudioPickerModal {

/// @brief Called with the chosen clip's path/asset ID
using Callback = std::function<void(std::string)>;

/// @brief Queue opening the picker
/// @details Only one picker can be pending at a time.
/// @param projectAudioDir The open project's audio/ directory
/// @param currentValue The field's current value, pre-filled into the manual
///                     entry field
/// @param callback Fired once, only on a successful pick/confirm (never on cancel)
void request(const std::filesystem::path& projectAudioDir, const std::string& currentValue, Callback callback);

/// @brief Draw the modal if it's open
void draw();

} // namespace Aello::Edit::AudioPickerModal
