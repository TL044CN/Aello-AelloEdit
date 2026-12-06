/**
 * @file PreviewIcons.cpp
 * @author Shodan
 * @brief Generic per-asset-kind icons and small CPU-baked preview thumbnails
 * @version 0.1
 * @date 2026-08-30
 *
 * @copyright Copyright (c) 2026
 *
 */
#include "AelloEdit/PreviewIcons.hpp"

#include <Aello/Resource/IFontAsset.hpp>

#include <imgui.h>

#include <algorithm>
#include <cmath>

namespace Aello::Edit {

void drawGenericIcon(ImDrawList& drawList, const ImVec2& min, const ImVec2& max, IconKind kind) {
    ImVec2 center((min.x + max.x) * 0.5f, (min.y + max.y) * 0.5f);
    float w = max.x - min.x;
    float h = max.y - min.y;
    float r = std::min(w, h) * 0.5f;

    switch (kind) {
    case IconKind::Particle: {
        drawList.AddCircleFilled(ImVec2(center.x, center.y + h * 0.18f), r * 0.32f, IM_COL32(255, 140, 40, 255));
        drawList.AddCircleFilled(ImVec2(center.x - w * 0.2f, center.y - h * 0.08f), r * 0.2f,
                                 IM_COL32(255, 190, 70, 230));
        drawList.AddCircleFilled(ImVec2(center.x + w * 0.18f, center.y - h * 0.2f), r * 0.15f,
                                 IM_COL32(255, 220, 120, 200));
        drawList.AddCircleFilled(ImVec2(center.x, center.y - h * 0.36f), r * 0.09f, IM_COL32(255, 240, 180, 170));
        break;
    }
    case IconKind::Material: {
        drawList.AddCircleFilled(center, r * 0.85f, IM_COL32(200, 160, 90, 255));
        drawList.AddCircle(center, r * 0.85f, IM_COL32(255, 255, 255, 40), 0, 1.5f);
        break;
    }
    case IconKind::Texture: {
        drawList.AddRectFilled(min, max, IM_COL32(90, 130, 200, 255), 3.0f);
        drawList.AddRect(min, max, IM_COL32(255, 255, 255, 60), 3.0f, 0, 1.5f);
        ImVec2 sun(min.x + w * 0.28f, min.y + h * 0.32f);
        drawList.AddCircleFilled(sun, r * 0.18f, IM_COL32(255, 235, 180, 255));
        ImVec2 mtn0(min.x + w * 0.12f, max.y - h * 0.18f);
        ImVec2 mtn1(min.x + w * 0.45f, min.y + h * 0.45f);
        ImVec2 mtn2(min.x + w * 0.78f, max.y - h * 0.18f);
        drawList.AddTriangleFilled(mtn0, mtn1, mtn2, IM_COL32(60, 90, 60, 255));
        break;
    }
    case IconKind::Mesh: {
        ImVec2 top(center.x, min.y + h * 0.15f);
        ImVec2 left(min.x + w * 0.15f, max.y - h * 0.15f);
        ImVec2 right(max.x - w * 0.15f, max.y - h * 0.15f);
        ImVec2 mid(center.x, center.y + h * 0.05f);
        drawList.AddTriangleFilled(top, left, right, IM_COL32(150, 150, 160, 255));
        drawList.AddLine(top, mid, IM_COL32(90, 90, 100, 255), 1.5f);
        drawList.AddLine(left, mid, IM_COL32(90, 90, 100, 255), 1.5f);
        drawList.AddLine(right, mid, IM_COL32(90, 90, 100, 255), 1.5f);
        break;
    }
    case IconKind::Entity: {
        drawList.AddRect(min, max, IM_COL32(150, 200, 150, 200), 3.0f, 0, 1.5f);
        drawList.AddCircleFilled(center, r * 0.3f, IM_COL32(150, 200, 150, 255));
        break;
    }
    case IconKind::World: {
        drawList.AddCircle(center, r * 0.85f, IM_COL32(140, 170, 220, 255), 0, 2.0f);
        drawList.AddEllipse(center, ImVec2(r * 0.85f, r * 0.35f), IM_COL32(140, 170, 220, 255), 0.0f, 0, 1.5f);
        drawList.AddLine(ImVec2(center.x, min.y + h * 0.1f), ImVec2(center.x, max.y - h * 0.1f),
                         IM_COL32(140, 170, 220, 255), 1.5f);
        break;
    }
    case IconKind::Font: {
        ImVec2 textPos(min.x + w * 0.15f, min.y + h * 0.2f);
        drawList.AddText(textPos, IM_COL32(230, 230, 230, 255), "Aa");
        break;
    }
    case IconKind::Sound: {
        ImVec2 boxMin(min.x + w * 0.2f, center.y - h * 0.15f);
        ImVec2 boxMax(min.x + w * 0.45f, center.y + h * 0.15f);
        drawList.AddRectFilled(boxMin, boxMax, IM_COL32(200, 150, 90, 255));
        ImVec2 tip0(boxMax.x, min.y + h * 0.2f);
        ImVec2 tip1(boxMax.x, max.y - h * 0.2f);
        ImVec2 tip2(min.x + w * 0.7f, center.y);
        drawList.AddTriangleFilled(tip0, tip1, tip2, IM_COL32(200, 150, 90, 255));
        drawList.AddCircle(center, r * 0.75f, IM_COL32(200, 150, 90, 130), 0, 1.5f);
        break;
    }
    case IconKind::Shader: {
        drawList.AddRectFilled(min, max, IM_COL32(70, 70, 90, 255), 3.0f);
        drawList.AddRect(min, max, IM_COL32(255, 255, 255, 40), 3.0f, 0, 1.5f);
        ImVec2 chevronLeftTip(min.x + w * 0.3f, center.y);
        drawList.AddLine(ImVec2(min.x + w * 0.42f, min.y + h * 0.3f), chevronLeftTip, IM_COL32(160, 210, 255, 255),
                         1.5f);
        drawList.AddLine(chevronLeftTip, ImVec2(min.x + w * 0.42f, max.y - h * 0.3f), IM_COL32(160, 210, 255, 255),
                         1.5f);
        ImVec2 chevronRightTip(max.x - w * 0.3f, center.y);
        drawList.AddLine(ImVec2(max.x - w * 0.42f, min.y + h * 0.3f), chevronRightTip, IM_COL32(160, 210, 255, 255),
                         1.5f);
        drawList.AddLine(chevronRightTip, ImVec2(max.x - w * 0.42f, max.y - h * 0.3f), IM_COL32(160, 210, 255, 255),
                         1.5f);
        break;
    }
    case IconKind::Script: {
        ImVec2 pageMin(min.x + w * 0.2f, min.y + h * 0.12f);
        ImVec2 pageMax(max.x - w * 0.2f, max.y - h * 0.12f);
        drawList.AddRectFilled(pageMin, pageMax, IM_COL32(60, 50, 80, 255), 2.0f);
        drawList.AddRect(pageMin, pageMax, IM_COL32(255, 255, 255, 45), 2.0f, 0, 1.5f);
        ImVec2 braceTop(center.x - w * 0.02f, pageMin.y + h * 0.16f);
        ImVec2 braceMid(center.x - w * 0.14f, center.y);
        ImVec2 braceBottom(center.x - w * 0.02f, pageMax.y - h * 0.16f);
        drawList.AddLine(braceTop, braceMid, IM_COL32(180, 140, 230, 255), 1.5f);
        drawList.AddLine(braceMid, braceBottom, IM_COL32(180, 140, 230, 255), 1.5f);
        ImVec2 braceTop2(center.x + w * 0.06f, pageMin.y + h * 0.16f);
        ImVec2 braceMid2(center.x + w * 0.18f, center.y);
        ImVec2 braceBottom2(center.x + w * 0.06f, pageMax.y - h * 0.16f);
        drawList.AddLine(braceTop2, braceMid2, IM_COL32(180, 140, 230, 255), 1.5f);
        drawList.AddLine(braceMid2, braceBottom2, IM_COL32(180, 140, 230, 255), 1.5f);
        break;
    }
    }
}

std::vector<uint8_t> bakeLitSpherePixels(uint32_t size, const glm::vec3& baseColor, float roughness, float metallic,
                                         const glm::vec3& emissive) {
    std::vector<uint8_t> pixels(static_cast<size_t>(size) * size * 4, 0);
    glm::vec3 lightDir = glm::normalize(glm::vec3(-0.5f, 0.6f, 1.0f));
    glm::vec3 viewDir(0.0f, 0.0f, 1.0f);
    glm::vec3 halfVec = glm::normalize(lightDir + viewDir);
    float shininess = glm::mix(4.0f, 128.0f, glm::clamp(1.0f - roughness, 0.0f, 1.0f));
    glm::vec3 specularTint = glm::mix(glm::vec3(0.04f), baseColor, glm::clamp(metallic, 0.0f, 1.0f));
    float radius = static_cast<float>(size) * 0.5f;
    glm::vec2 center(radius, radius);

    for (uint32_t y = 0; y < size; ++y) {
        for (uint32_t x = 0; x < size; ++x) {
            glm::vec2 p(static_cast<float>(x) + 0.5f - center.x, static_cast<float>(y) + 0.5f - center.y);
            float distSq = glm::dot(p, p);
            size_t index = (static_cast<size_t>(y) * size + x) * 4;

            if (distSq > radius * radius) {
                pixels[index + 3] = 0;
                continue;
            }

            float z = std::sqrt(std::max(0.0f, radius * radius - distSq));
            glm::vec3 normal = glm::normalize(glm::vec3(p.x, -p.y, z));
            float ndotl = std::max(0.0f, glm::dot(normal, lightDir));
            float ndoth = std::max(0.0f, glm::dot(normal, halfVec));

            glm::vec3 diffuse = baseColor * (1.0f - metallic) * (0.2f + 0.8f * ndotl);
            float specularStrength = std::pow(ndoth, shininess) * (1.0f - roughness * 0.7f);
            glm::vec3 specular = specularTint * specularStrength;
            glm::vec3 color = glm::clamp(diffuse + specular + emissive, glm::vec3(0.0f), glm::vec3(1.0f));

            pixels[index + 0] = static_cast<uint8_t>(color.r * 255.0f);
            pixels[index + 1] = static_cast<uint8_t>(color.g * 255.0f);
            pixels[index + 2] = static_cast<uint8_t>(color.b * 255.0f);
            pixels[index + 3] = 255;
        }
    }
    return pixels;
}

namespace {

/// @brief Composite one R8-coverage glyph, cropped from the font's own atlas, onto
///        `dst` (RGBA8, white-on-transparent) at `dstOrigin`, scaled to fit `boxSize`
///        while preserving the glyph's own aspect ratio
void blitGlyph(const FontAtlasData& atlas, char codepoint, std::vector<uint8_t>& dst, uint32_t dstSize,
               const glm::ivec2& dstOrigin, const glm::ivec2& boxSize) {
    auto it = atlas.glyphs.find(codepoint);
    if (it == atlas.glyphs.end()) return;
    const GlyphInfo& glyph = it->second;
    if (glyph.sizePx.x <= 0.0f || glyph.sizePx.y <= 0.0f) return;

    int srcX = static_cast<int>(glyph.uv.offset.x * static_cast<float>(atlas.width));
    int srcY = static_cast<int>(glyph.uv.offset.y * static_cast<float>(atlas.height));
    int srcW = static_cast<int>(glyph.sizePx.x);
    int srcH = static_cast<int>(glyph.sizePx.y);

    float scale = std::min(static_cast<float>(boxSize.x) / static_cast<float>(srcW),
                           static_cast<float>(boxSize.y) / static_cast<float>(srcH));
    int outW = std::max(1, static_cast<int>(static_cast<float>(srcW) * scale));
    int outH = std::max(1, static_cast<int>(static_cast<float>(srcH) * scale));
    int offsetX = dstOrigin.x + (boxSize.x - outW) / 2;
    int offsetY = dstOrigin.y + (boxSize.y - outH) / 2;

    for (int y = 0; y < outH; ++y) {
        int sy = std::min(srcH - 1, static_cast<int>(static_cast<float>(y) / scale));
        for (int x = 0; x < outW; ++x) {
            int sx = std::min(srcW - 1, static_cast<int>(static_cast<float>(x) / scale));
            size_t srcIndex = static_cast<size_t>(srcY + sy) * atlas.width + static_cast<size_t>(srcX + sx);
            if (srcIndex >= atlas.pixels.size()) continue;
            uint8_t coverage = atlas.pixels[srcIndex];

            int dx = offsetX + x;
            int dy = offsetY + y;
            if (dx < 0 || dy < 0 || dx >= static_cast<int>(dstSize) || dy >= static_cast<int>(dstSize)) continue;
            size_t dstIndex = (static_cast<size_t>(dy) * dstSize + static_cast<size_t>(dx)) * 4;

            dst[dstIndex + 0] = 255;
            dst[dstIndex + 1] = 255;
            dst[dstIndex + 2] = 255;
            dst[dstIndex + 3] = std::max(dst[dstIndex + 3], coverage);
        }
    }
}

} // namespace

std::vector<uint8_t> bakeFontGlyphPreviewPixels(const FontAtlasData& atlas, uint32_t size) {
    std::vector<uint8_t> pixels(static_cast<size_t>(size) * size * 4, 0);
    glm::ivec2 boxSize(static_cast<int>(size) / 2, static_cast<int>(size));
    blitGlyph(atlas, 'A', pixels, size, glm::ivec2(0, 0), boxSize);
    blitGlyph(atlas, 'a', pixels, size, glm::ivec2(boxSize.x, 0), boxSize);
    return pixels;
}

} // namespace Aello::Edit
