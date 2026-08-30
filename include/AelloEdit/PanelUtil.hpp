/**
 * @file PanelUtil.hpp
 * @author Shodan
 * @brief Small ImGui layout helpers shared by the editor's panels
 * @version 0.1
 * @date 2026-08-30
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include <imgui.h>

#include <algorithm>

namespace Aello::Edit {

/// @brief Advance the cursor X so the next item of width `itemWidth` is
///        horizontally centered in the remaining content region
inline void centerNextItemHorizontally(float itemWidth) {
    float indent = std::max(0.0f, (ImGui::GetContentRegionAvail().x - itemWidth) * 0.5f);
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + indent);
}

} // namespace Aello::Edit
