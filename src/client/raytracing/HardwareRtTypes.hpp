#pragma once

#include <cstdint>

#include <glm/glm.hpp>

/**
 * What the shader reads for each instance of the hardware TLAS. It is indexed
 * by the instance custom index, which is the position of the instance in the
 * TLAS instance list. Must match InstanceMetadata in shadow_rayquery.glsl
 * (std430).
 *
 * It is the same for every instance of a BLAS, and is copied from the BLAS.
 */
struct HardwareInstanceMetadata
{
    uint64_t vertexAddress; // 8
    uint64_t indexAddress; // 8

    uint32_t materialIndex; // 4
    uint32_t firstTriangle; // 4, first triangle of the submesh in the index buffer

    uint32_t pad0; // 4
    uint32_t pad1; // 4
}; // 32

static_assert(sizeof(HardwareInstanceMetadata) == 32, "HardwareInstanceMetadata must match the GLSL std430 layout");

/// glm matrices are column-major 4x4; VkTransformMatrixKHR is a row-major 3x4.
inline void toRowMajor3x4(
    const glm::mat4& matrix,
    float out[3][4]
)
{
    for (int row = 0; row < 3; ++row)
        for (int column = 0; column < 4; ++column)
            out[row][column] = matrix[column][row];
}