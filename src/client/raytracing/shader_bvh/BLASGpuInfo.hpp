#pragma once

#include <cstdint>

/**
 * Everything the GPU needs to know about one BLAS, filled in when the BLAS is
 * created and uploaded. It is the same for every instance of that BLAS (a
 * BLAS is one submesh of one mesh), so it is kept once per BLAS and not once
 * per TLAS entry.
 */
struct BLASGpuInfo
{
    // Where the BLAS lives in the GPU buffers.
    uint32_t nodeOffset = 0;
    uint32_t nodeCount = 0;
    uint32_t instanceOffset = 0;
    uint32_t instanceCount = 0;

    // Geometry the leaf entries point into (device addresses of the mesh).
    uint64_t vertexAddress = 0;
    uint64_t indexAddress = 0;

    // Material of the submesh.
    uint32_t materialIndex = 0;
};