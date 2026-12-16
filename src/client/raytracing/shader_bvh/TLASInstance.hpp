#pragma once

#include <cstdint>

#include <glm/glm.hpp>

constexpr uint32_t INVALID_USER_ID = 0xFFFFFFFFu;

/**
 * One entry of a TLAS: a BLAS placed in the world. This is the part shared by
 * client and server. The client adds what the GPU needs (buffer addresses,
 * offsets, material) in TLASInstanceGPU.
 */
struct TLASInstance
{
    glm::mat4 inverseTransform; // world space -> BLAS space

    uint32_t blasIndex; // which BLAS (AS::index)
    uint32_t submeshIndex; // which submesh of the asset this entry is
    uint32_t userId; // owner chosen by the caller (entity id), or INVALID_USER_ID
};