/**
 * @file ComponentInspectorDraw.hpp
 * @author Shodan
 * @brief Generic ImGui field editor for any reflected ECS component - shared
 *        by InspectorPanel.cpp and ComponentDrawRegistrations.cpp
 * @version 0.1
 * @date 2026-08-30
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include <Aello/ECS/Reflect.hpp>

#include <imgui.h>

#include <glm/gtc/quaternion.hpp>
#include <glm/mat3x3.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <span>
#include <string>
#include <type_traits>

namespace Aello::Edit {

namespace Detail {

/// @brief Decompose `value` into extrinsic-XYZ Euler degrees (apply X, then
///        Y, then Z - i.e. the rotation matrix is Rz*Ry*Rx) - the exact
///        inverse of eulerDegreesToQuat() below, hand-derived from Rz*Ry*Rx's
///        closed form rather than glm::eulerAngles()/pitch()/yaw()/roll(),
///        which use a mismatched convention against glm::quat(vec3) and
///        silently flip the sign of the X and Z axes for compound rotations
///        (that mismatch was the actual cause of "the first and third
///        rotation fields spin the wrong way").
inline glm::vec3 quatToEulerDegrees(const glm::quat& value) {
    glm::mat3 m = glm::mat3_cast(value);
    glm::vec3 radians;
    // m[col][row] (glm is column-major) - see this function's own doc comment
    // for the Rz*Ry*Rx derivation these indices come from.
    float sinY = std::clamp(-m[0][2], -1.0f, 1.0f);
    radians.y = std::asin(sinY);
    float cosY = std::cos(radians.y); // >= 0, asin's principal range is [-90,90]
    if (cosY > 1e-6f) {
        radians.x = std::atan2(m[1][2], m[2][2]);
        radians.z = std::atan2(m[0][1], m[0][0]);
    } else {
        // Gimbal lock (pitch at +-90deg): X and Z become the same axis - fold
        // everything into Z, leave X at 0, rather than an undefined atan2(0,0).
        radians.x = 0.0f;
        radians.z = std::atan2(-m[1][0], m[1][1]);
    }
    return glm::degrees(radians);
}

/// @brief The exact inverse of quatToEulerDegrees() above - see its own doc
///        comment
inline glm::quat eulerDegreesToQuat(const glm::vec3& degrees) {
    glm::vec3 radians = glm::radians(degrees);
    glm::quat qx = glm::angleAxis(radians.x, glm::vec3(1.0f, 0.0f, 0.0f));
    glm::quat qy = glm::angleAxis(radians.y, glm::vec3(0.0f, 1.0f, 0.0f));
    glm::quat qz = glm::angleAxis(radians.z, glm::vec3(0.0f, 0.0f, 1.0f));
    return qz * qy * qx;
}

} // namespace Detail

/// @brief A row of "X" "Y" "Z" labels aligned over the three sub-columns of the
///        DragFloat3 widgets drawComponentInspector() draws for a vec3 field -
///        call once directly above a block of vec3 fields (e.g. Transform's
///        position/rotation/scale) so it's clear which column is which axis
inline void drawVec3AxisHeader() {
    const ImGuiStyle& style = ImGui::GetStyle();
    float fullWidth = ImGui::CalcItemWidth();
    float innerSpacing = style.ItemInnerSpacing.x;
    float partWidth = std::max(1.0f, (fullWidth - innerSpacing * 2.0f) / 3.0f);
    float baseX = ImGui::GetCursorPosX();

    ImGui::PushStyleColor(ImGuiCol_Text, style.Colors[ImGuiCol_TextDisabled]);
    for (int axis = 0; axis < 3; ++axis) {
        const char* label = axis == 0 ? "X" : axis == 1 ? "Y" : "Z";
        float columnCenterX = baseX + axis * (partWidth + innerSpacing) + partWidth * 0.5f;
        if (axis > 0) ImGui::SameLine();
        ImGui::SetCursorPosX(columnCenterX - ImGui::CalcTextSize(label).x * 0.5f);
        ImGui::TextUnformatted(label);
    }
    ImGui::PopStyleColor();
}

template<typename FieldT> bool drawField(const char* name, FieldT& value);

template<> inline bool drawField<float>(const char* name, float& value) {
    return ImGui::DragFloat(name, &value, 0.01f);
}

template<> inline bool drawField<glm::vec2>(const char* name, glm::vec2& value) {
    return ImGui::DragFloat2(name, &value.x, 0.01f);
}

template<> inline bool drawField<glm::vec3>(const char* name, glm::vec3& value) {
    return ImGui::DragFloat3(name, &value.x, 0.01f);
}

template<> inline bool drawField<glm::vec4>(const char* name, glm::vec4& value) {
    return ImGui::DragFloat4(name, &value.x, 0.01f);
}

template<> inline bool drawField<int>(const char* name, int& value) {
    return ImGui::DragInt(name, &value);
}

template<> inline bool drawField<bool>(const char* name, bool& value) {
    return ImGui::Checkbox(name, &value);
}

template<> inline bool drawField<glm::quat>(const char* name, glm::quat& value) {
    glm::vec3 eulerDegrees = glm::degrees(glm::eulerAngles(value));
    if (not ImGui::DragFloat3(name, &eulerDegrees.x, 0.5f)) return false;
    value = glm::quat(glm::radians(eulerDegrees));
    return true;
}

template<> inline bool drawField<std::string>(const char* name, std::string& value) {
    char buffer[256];
    std::strncpy(buffer, value.c_str(), sizeof(buffer) - 1);
    buffer[sizeof(buffer) - 1] = '\0';
    if (not ImGui::InputText(name, buffer, sizeof(buffer))) return false;
    value = buffer;
    return true;
}

/// @brief Draw one ImGui widget per reflected field of `component`, in
///        declaration order
/// @return True if any field was edited this frame
template<Reflected T> bool drawComponentInspector(T& component) {
    bool changed = false;
    Aello::forEachField<T>([&](const auto& field) {
        using FieldT = std::decay_t<decltype(field.get(component))>;
        std::string label(field.name);
        ImGui::PushID(label.c_str());
        if (drawField<FieldT>(label.c_str(), field.get(component))) changed = true;
        ImGui::PopID();
    });
    return changed;
}

/// @brief drawComponentInspector() for a component known only through its
///        type-erased ErasedField list (see ComponentRegistryEntry::fields) -
///        the generic path for every component AelloEdit doesn't hand-draw
/// @param component Pointer to the live component instance
/// @param fields The component's reflected fields
/// @return True if any field was edited this frame
inline bool drawErasedFields(void* component, std::span<const Aello::ErasedField> fields) {
    auto* base = static_cast<std::byte*>(component);
    bool changed = false;
    for (const Aello::ErasedField& field : fields) {
        std::string label(field.name);
        void* value = base + field.offset;
        ImGui::PushID(label.c_str());
        using Kind = Aello::ErasedField::Kind;
        switch (field.kind) {
        case Kind::Float:
            changed |= drawField<float>(label.c_str(), *static_cast<float*>(value));
            break;
        case Kind::Int:
            changed |= drawField<int>(label.c_str(), *static_cast<int*>(value));
            break;
        case Kind::Bool:
            changed |= drawField<bool>(label.c_str(), *static_cast<bool*>(value));
            break;
        case Kind::Vec2:
            changed |= drawField<glm::vec2>(label.c_str(), *static_cast<glm::vec2*>(value));
            break;
        case Kind::Vec3:
            changed |= drawField<glm::vec3>(label.c_str(), *static_cast<glm::vec3*>(value));
            break;
        case Kind::Vec4:
            changed |= drawField<glm::vec4>(label.c_str(), *static_cast<glm::vec4*>(value));
            break;
        case Kind::Quat:
            changed |= drawField<glm::quat>(label.c_str(), *static_cast<glm::quat*>(value));
            break;
        case Kind::String:
            changed |= drawField<std::string>(label.c_str(), *static_cast<std::string*>(value));
            break;
        case Kind::Unknown:
            ImGui::TextDisabled("%s (unsupported type)", label.c_str());
            break;
        }
        ImGui::PopID();
    }
    return changed;
}

} // namespace Aello::Edit
