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

/// @brief The primitive shapes "Add Primitive" can spawn
/// @ingroup cpp_api
enum class PrimitiveKind { Plane, Cube, Sphere };

/// @brief Which world plane a spawned Plane primitive lies in (its normal axis).
///        XZ is the usual horizontal floor.
/// @ingroup cpp_api
enum class PlaneAxis { XZ, XY, YZ };

/// @brief Write a Wavefront OBJ for `kind` to `path` (a 1x1 XZ plane, a unit
///        cube, or a radius-0.5 UV sphere - all centred on the origin). The file
///        loads through the ordinary ResourceManager OBJ path, so it shows in
///        the Resources browser and hot-reloads like any imported mesh.
/// @throws std::ios_base::failure equivalents via the stream if the write fails
void writePrimitiveObj(const std::filesystem::path& path, PrimitiveKind kind);

/// @brief The lowercase file stem / catalog-id suffix for `kind` ("plane" etc.)
const char* primitiveStem(PrimitiveKind kind);

} // namespace Aello::Edit
