#pragma once

#include <cstdint>

#include <glm/glm.hpp>

/**
 * What the shader reads for each TLAS entry. Must match the GLSL
 * TLASInstance struct in bvh.glsl (std430).
 *
 * Built at upload time from the shared TLASInstance plus the BLASGpuInfo of
 * its BLAS.
 */
struct TLASInstanceGPU
{
    glm::mat4 inverseTransform; //64

    uint64_t vertexAddress; //8
    uint64_t indexAddress; //8

    uint32_t blasIndex; //4
    uint32_t nodeOffset; //4, where this BLAS starts in the BLAS node buffer
    uint32_t nodeCount; //4
    uint32_t instanceOffset; //4, where its leaf entries start in the BLAS instance buffer

    uint32_t materialIndex; //4
    uint32_t submeshIndex; //4
    uint32_t userId; //4
    uint32_t pad0; //4
}; //112

static_assert(sizeof(TLASInstanceGPU) == 112, "TLASInstanceGPU must match the GLSL std430 layout");