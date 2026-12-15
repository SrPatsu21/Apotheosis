#pragma once

#include <algorithm>
#include <cstdint>
#include <vector>

#include "common/accel/BVHUtils.hpp"

/**
 * Split policy: median of the primitive count along the longest centroid axis.
 * Cheap to run and always balanced.
 *
 * A split policy partitions primitives[begin, end) in place and returns the
 * index where the second part starts. begin < result < end, so end - begin
 * must be at least 2.
 */
struct MedianSplit
{
    template<typename PrimitiveType>
    static uint32_t split(
        std::vector<PrimitiveType>& primitives,
        uint32_t begin,
        uint32_t end
    )
    {
        const AABB centroidBounds =
            BVHUtils::computeCentroidBounds(primitives, begin, end);

        const int axis = BVHUtils::selectSplitAxis(centroidBounds);

        const uint32_t mid = begin + (end - begin) / 2;

        std::nth_element(
            primitives.begin() + begin,
            primitives.begin() + mid,
            primitives.begin() + end,
            [axis](const PrimitiveType& a, const PrimitiveType& b)
            {
                return
                    a.getBounds().getCenterAxis(axis) <
                    b.getBounds().getCenterAxis(axis);
            }
        );

        return mid;
    }
};