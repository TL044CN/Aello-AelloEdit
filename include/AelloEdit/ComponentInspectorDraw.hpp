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

#include <cstring>
#include <string>
#include <type_traits>

namespace Aello::Edit {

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

} // namespace Aello::Edit
