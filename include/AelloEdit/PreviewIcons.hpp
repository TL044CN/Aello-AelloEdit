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

/// @brief What kind of asset a generic (no real content to show yet - unloaded, or no
///        useful visual - meshes/sounds) icon represents, purely to pick a distinct
///        shape/color so rows stay visually distinguishable by type at a glance
/// @ingroup cpp_api
enum class IconKind { Material, Texture, Mesh, Entity, World, Font, Sound, Shader, Script };

/// @brief Draw a simple flat vector icon for `kind` into the `min`/`max` box
/// @details Deliberately plain geometric shapes (no image assets vendored) - a
///          filled circle for Material, a picture-frame rect for Texture, a
///          triangle for Mesh, a small dot-in-box for Entity, a globe-ish ring for
///          World, "Aa" text for Font, a speaker shape for Sound - each in its own
///          flat color so the type reads instantly even before anything is loaded.
void drawGenericIcon(ImDrawList& drawList, const ImVec2& min, const ImVec2& max, IconKind kind);

/// @brief Bake a small analytic Blinn-Phong-shaded sphere, standing in for a real
///        lit-sphere material preview without needing GPU offscreen-render
///        readback (no such capability exists in the engine today)
/// @param size Width/height of the square RGBA8 buffer to bake, in pixels
/// @param baseColor The material's own albedo, used as the sphere's diffuse tint
/// @param roughness [0,1] - lower gives a tighter, brighter specular highlight
/// @param metallic [0,1] - dims the diffuse term and tints the specular by
///                 baseColor instead of white, same convention as the real shader
/// @param emissive Added on top, unaffected by lighting, so it stays visible even
///                 on the sphere's own shadowed side
/// @return RGBA8 pixels, tightly packed row-major, size*size*4 bytes - transparent
///         outside the circle
std::vector<uint8_t> bakeLitSpherePixels(uint32_t size, const glm::vec3& baseColor, float roughness = 0.5f,
                                         float metallic = 0.0f, const glm::vec3& emissive = glm::vec3(0.0f));

/// @brief Bake a small preview showing a font's own real "A"/"a" glyphs side by side
/// @details Samples the actual rasterized coverage bitmap for both glyphs out of the
///          font's own atlas (IFontAsset::getAtlasData()) - a real look at the font,
///          not a generic placeholder - composited white-on-transparent onto an
///          RGBA8 canvas so it packs into the same shared preview atlas any other
///          thumbnail does.
/// @param atlas The font's own rasterized glyph atlas (R8 coverage, row-major)
/// @param size Width/height of the square RGBA8 buffer to bake, in pixels
/// @return RGBA8 pixels, tightly packed row-major, size*size*4 bytes
std::vector<uint8_t> bakeFontGlyphPreviewPixels(const FontAtlasData& atlas, uint32_t size);

} // namespace Aello::Edit
