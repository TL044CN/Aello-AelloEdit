/**
 * @file ShaderPickerModal.hpp
 * @author Shodan
 * @brief A modal picking (or creating) a shader for one of a material's slots
 * @version 0.1
 * @date 2026-08-29
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include <filesystem>
#include <functional>

namespace Aello::Edit::ShaderPickerModal {

/// @brief Which shader slot this picker is filling
/// @ingroup cpp_api
enum class Stage { Vertex, Fragment };

/// Called with the chosen shader's compiled .spv path (not fired on cancel).
using Callback = std::function<void(std::filesystem::path)>;

/// @brief Queue opening the picker.
/// @note The chosen or newly-created source is compiled before firing the callback.
/// @param projectShadersDir The open project's shaders/ directory.
/// @param stage Which shader slot to fill.
/// @param callback Fired on successful pick or create (never on cancel).
void request(const std::filesystem::path& projectShadersDir, Stage stage, Callback callback);

/// @brief Draw the pending picker and fire its callback when complete.
void draw();

} // namespace Aello::Edit::ShaderPickerModal
