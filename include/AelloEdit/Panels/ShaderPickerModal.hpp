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

/// @brief Which shader slot this picker is filling - decides the starter
///        template used by "+ New Shader" (see ShaderTemplates.hpp)
enum class Stage { Vertex, Fragment };

/// @brief Called with the chosen (or newly-created) shader's compiled .spv
///        path - not fired at all if the user cancels
using Callback = std::function<void(std::filesystem::path)>;

/// @brief Queue opening the picker - drawn (and its callback fired) from the
///        next draw() call onward
/// @details Lists every shader source file found directly under
///          `projectShadersDir` (any stage - a vertex shader picker isn't
///          barred from picking a source someone happens to have named like a
///          fragment shader; the stage guess only decides what a brand-new
///          shader's template looks like) as a plain Selectable row, plus a
///          "+ New Shader" button that prompts for a name (via
///          FileDialog::requestPromptText) and writes the matching
///          ShaderTemplates starter source. Either way, the chosen/created
///          source is compiled via ShaderCompiler::compile() before the
///          callback fires, so the returned path is always a real, just-built
///          .spv - this is also what makes clicking an existing-but-uncompiled
///          shader "just work" (see Aello_Edit's own doc notes on the material
///          editor's "create the shader if it doesn't exist yet" requirement).
///          Only one picker (and at most one FileDialog, which this reuses for
///          the name prompt) can be pending at a time.
/// @param projectShadersDir The open project's shaders/ directory
/// @param stage Which slot this is filling - see Stage's own doc comment
/// @param callback Fired once, only on a successful pick/create (never on cancel)
void request(const std::filesystem::path& projectShadersDir, Stage stage, Callback callback);

/// @brief Draw the pending picker, if any, and fire its callback once the user
///        picks or creates a shader
/// @details Call once per frame from an ImGui-drawing layer's onRender(),
///          after FileDialog::draw() (the "+ New Shader" name prompt nests a
///          FileDialog request, which must resolve on the same frame ordering).
void draw();

} // namespace Aello::Edit::ShaderPickerModal
