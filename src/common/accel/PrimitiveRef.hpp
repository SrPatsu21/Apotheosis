#pragma once

#include "common/geometry/AABB.hpp"
#include <cstdint>

struct PrimitiveRef
{
    AABB bounds;

    uint32_t index;
    uint32_t count;
    uint32_t materialIndex;

    const AABB& getBounds() const
    {
        return bounds;
    }
};