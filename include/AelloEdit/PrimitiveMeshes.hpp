/**
 * @file PrimitiveMeshes.hpp
 * @author Shodan
 * @brief Generates a plane / cube / sphere OBJ so the editor can spawn a
 *        physics-ready primitive entity without a hand-authored mesh file
 * @version 0.1
 * @date 2026-09-01
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include <filesystem>

namespace Aello::Edit {

/// @brief Primitive shape kinds.
enum class PrimitiveKind { Plane, Cube, Sphere };

/// @brief Plane orientation: which world axis is the normal.
enum class PlaneAxis { XZ, XY, YZ };

/// @brief Write a primitive shape OBJ file.
void writePrimitiveObj(const std::filesystem::path& path, PrimitiveKind kind);

/// @brief Get the file stem for a primitive kind (e.g. "plane").
const char* primitiveStem(PrimitiveKind kind);

} // namespace Aello::Edit
