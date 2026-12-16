#pragma once

#include "common/geometry/AABB.hpp"
#include <cstdint>

struct PrimitiveRef
{
    AABB bounds;


    uint32_t index; // first triangle (BLAS) or input index (TLAS)
    uint32_t count; // triangle count (BLAS) or 1 (TLAS)

    const AABB& getBounds() const
    {
        return bounds;
    }
};