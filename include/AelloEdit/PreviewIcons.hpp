/**
 * @file PreviewIcons.hpp
 * @author Shodan
 * @brief Generic per-asset-kind icons and small CPU-baked preview thumbnails
 * @version 0.1
 * @date 2026-08-29
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include <cstdint>
#include <glm/glm.hpp>
#include <vector>

struct ImDrawList;
struct ImVec2;

namespace Aello {

struct FontAtlasData;

} // namespace Aello

namespace Aello::Edit {

/// @brief Asset type icon kind.
enum class IconKind { Material, Texture, Mesh, Entity, World, Font, Sound, Shader, Script, Particle };

/// @brief Draw a type icon into the specified box.
void drawGenericIcon(ImDrawList& drawList, const ImVec2& min, const ImVec2& max, IconKind kind);

/// @brief Bake a CPU-rendered lit-sphere material preview.
/// @param size Preview size in pixels (square)
/// @param baseColor Material albedo
/// @param roughness [0,1] for specular highlight
/// @param metallic [0,1] affects diffuse and specular
/// @param emissive Added on top, always visible
/// @return RGBA8 pixels (size*size*4 bytes, row-major)
std::vector<uint8_t> bakeLitSpherePixels(uint32_t size, const glm::vec3& baseColor, float roughness = 0.5f,
                                         float metallic = 0.0f, const glm::vec3& emissive = glm::vec3(0.0f));

/// @brief Bake a font preview showing glyphs A and a.
/// @param atlas Font's rasterized glyph atlas
/// @param size Preview size in pixels (square)
/// @return RGBA8 pixels (size*size*4 bytes, row-major)
std::vector<uint8_t> bakeFontGlyphPreviewPixels(const FontAtlasData& atlas, uint32_t size);

} // namespace Aello::Edit
