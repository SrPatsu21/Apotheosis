#pragma once

#include <cstdint>

#include <glm/glm.hpp>

#include "common/geometry/AABB.hpp"
#include "common/accel/nodes/TLASInstance.hpp"

/**
 * One BLAS placed in the world, as input of the TLAS build. The caller (the
 * client's RenderInstanceManager, the server's world) fills it in.
 */
struct TLASBuildInput
{
    AABB bounds; // world-space bounds of the placed BLAS
    glm::mat4 inverseTransform;

    uint32_t blasIndex = 0;
    uint32_t submeshIndex = 0;
    uint32_t userId = INVALID_USER_ID;
};