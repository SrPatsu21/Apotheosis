#pragma once

#include <glm/glm.hpp>

#include "common/geometry/AABB.hpp"

/// Bounds of the 8 transformed corners of `localBounds` (a world-space AABB
/// that contains the transformed box).
inline AABB transformAABB(
    const AABB& localBounds,
    const glm::mat4& transform
)
{
    AABB result;
    result.reset();

    const glm::vec4& min = localBounds.min;
    const glm::vec4& max = localBounds.max;

    const glm::vec4 corners[8] =
    {
        { min.x, min.y, min.z, 1.0f },
        { max.x, min.y, min.z, 1.0f },
        { min.x, max.y, min.z, 1.0f },
        { max.x, max.y, min.z, 1.0f },

        { min.x, min.y, max.z, 1.0f },
        { max.x, min.y, max.z, 1.0f },
        { min.x, max.y, max.z, 1.0f },
        { max.x, max.y, max.z, 1.0f }
    };

    for (const glm::vec4& corner : corners)
    {
        const glm::vec4 world = transform * corner;

        result.expand(glm::vec3(world));
    }

    return result;
}