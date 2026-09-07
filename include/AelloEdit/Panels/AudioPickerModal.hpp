/**
 * @file AudioPickerModal.hpp
 * @author Shodan
 * @brief Modal to pick audio clips or type paths and asset IDs.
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

/// @brief Queue opening the picker.
/// @note Only one picker can be pending at a time.
/// @param projectAudioDir The open project's audio/ directory.
/// @param currentValue The field's current value, pre-filled in the manual entry field.
/// @param callback Fired once only on successful pick or confirm (never on cancel).
void request(const std::filesystem::path& projectAudioDir, const std::string& currentValue, Callback callback);

/// @brief Draw the modal if it's open
void draw();

} // namespace Aello::Edit::AudioPickerModal
