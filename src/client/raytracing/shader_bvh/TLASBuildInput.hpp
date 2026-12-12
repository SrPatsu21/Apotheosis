#pragma once

#include "common/geometry/AABB.hpp"
#include "common/accel/AS.hpp"
#include "common/accel/nodes/BLASInstance.hpp"
#include "common/accel/config/accelerationStructureConfig.hpp"
#include "common/accel/nodes/TLASInstance.hpp"

struct TLASBuildInput
{
    AABB bounds;
    glm::mat4 inverseTransform;

    uint64_t vertexAddress;
    uint64_t indexAddress;

    AS<DefaultBLASNode, BLASInstance>* blas;

    uint32_t materialIndex = 0;
    uint32_t submeshIndex = 0;
    uint32_t userId = INVALID_USER_ID;
};