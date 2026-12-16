#pragma once

#include <string>

#include "common/assets/MeshImportData.hpp"

enum class ImportMode
{
    // Geometry, normals, tangents, UVs and materials (client).
    Full,

    // Geometry only (server). Normals, tangents and UVs are zero and no
    // materials are loaded. Submesh order and index ranges must be the same
    // as in Full mode, because hits are reported by submesh index.
    GeometryOnly
};

/**
 * The only Assimp entry point in the project. Returns plain CPU data.
 */
class AssimpModelLoader
{
public:

    static MeshImportData load(
        const std::string& path,
        ImportMode mode = ImportMode::Full
    );
};