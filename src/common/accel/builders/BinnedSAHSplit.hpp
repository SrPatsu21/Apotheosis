#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <vector>

#include "common/accel/BVHUtils.hpp"

/**
 * Split policy: binned surface area heuristic (SAH).
 *
 * Tries the three axes, bins the primitive centroids into BIN_COUNT bins on
 * each, and picks the axis and plane with the lowest
 *   area(left) * count(left) + area(right) * count(right).
 * Slower to build than MedianSplit, but the resulting tree traverses faster.
 * Falls back to the median when no plane separates the primitives (for
 * example when all centroids are equal).
 *
 * Only touches primitives[begin, end) and keeps no shared state, so it is safe
 * to call from several threads on disjoint ranges.
 *
 * Interface: see MedianSplit.
 */
struct BinnedSAHSplit
{
    static constexpr uint32_t BIN_COUNT = 16;

    template<typename PrimitiveType>
    static uint32_t split(
        std::vector<PrimitiveType>& primitives,
        uint32_t begin,
        uint32_t end
    )
    {
        const uint32_t count = end - begin;

        const AABB centroidBounds =
            BVHUtils::computeCentroidBounds(primitives, begin, end);

        const int preferredAxis = BVHUtils::selectSplitAxis(centroidBounds);

        float bestCost = std::numeric_limits<float>::max();

        int bestAxis = -1;
        uint32_t bestSplit = 0;

        for (int axisOffset = 0; axisOffset < 3; ++axisOffset)
        {
            const int axis = (preferredAxis + axisOffset) % 3;

            const float minCoord = centroidBounds.min[axis];
            const float extent = centroidBounds.max[axis] - minCoord;

            if (extent <= 0.000001f)
                continue;

            struct Bin
            {
                AABB bounds;
                uint32_t count = 0;
            };

            std::array<Bin, BIN_COUNT> bins{};

            for (uint32_t i = begin; i < end; ++i)
            {
                const AABB& bounds = primitives[i].getBounds();

                Bin& bin = bins[binOf(bounds.getCenterAxis(axis), minCoord, extent)];

                bin.bounds.expand(bounds);
                ++bin.count;
            }

            // Bounds and count of everything from bin i to the last one.
            std::array<AABB, BIN_COUNT> rightBounds;
            std::array<uint32_t, BIN_COUNT> rightCount{};

            {
                AABB accumulated;
                uint32_t accumulatedCount = 0;

                for (uint32_t i = BIN_COUNT - 1; i > 0; --i)
                {
                    accumulated.expand(bins[i].bounds);
                    accumulatedCount += bins[i].count;

                    rightBounds[i] = accumulated;
                    rightCount[i] = accumulatedCount;
                }
            }

            // Sweep the plane: left = bins 0..split, right = bins split+1..end.
            AABB leftBounds;
            uint32_t leftCount = 0;

            for (uint32_t split = 0; split + 1 < BIN_COUNT; ++split)
            {
                leftBounds.expand(bins[split].bounds);
                leftCount += bins[split].count;

                const uint32_t rightPrimitives = rightCount[split + 1];

                if (leftCount == 0 || rightPrimitives == 0)
                    continue;

                const float cost =
                    surfaceArea(leftBounds) * static_cast<float>(leftCount) +
                    surfaceArea(rightBounds[split + 1]) * static_cast<float>(rightPrimitives);

                if (cost < bestCost)
                {
                    bestCost = cost;
                    bestAxis = axis;
                    bestSplit = split;
                }
            }
        }

        if (bestAxis >= 0)
        {
            const float minCoord = centroidBounds.min[bestAxis];
            const float extent = centroidBounds.max[bestAxis] - minCoord;

            const auto middle = std::partition(
                primitives.begin() + begin,
                primitives.begin() + end,
                [&](const PrimitiveType& primitive)
                {
                    return
                        binOf(
                            primitive.getBounds().getCenterAxis(bestAxis),
                            minCoord,
                            extent
                        ) <= bestSplit;
                }
            );

            const uint32_t mid = static_cast<uint32_t>(middle - primitives.begin());

            if (mid != begin && mid != end)
                return mid;
        }

        // No usable plane: split by count.
        const int axis = bestAxis >= 0 ? bestAxis : preferredAxis;
        const uint32_t mid = begin + count / 2;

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

private:

    static uint32_t binOf(float centroid, float minCoord, float extent)
    {
        const float normalized =
            std::clamp((centroid - minCoord) / extent, 0.0f, 0.999999f);

        return std::min(
            static_cast<uint32_t>(normalized * static_cast<float>(BIN_COUNT)),
            BIN_COUNT - 1
        );
    }

    // Unlike AABB::surfaceArea, an empty (inverted) box has zero area.
    static float surfaceArea(const AABB& bounds)
    {
        const float dx = std::max(bounds.max.x - bounds.min.x, 0.0f);
        const float dy = std::max(bounds.max.y - bounds.min.y, 0.0f);
        const float dz = std::max(bounds.max.z - bounds.min.z, 0.0f);

        return 2.0f * (dx * dy + dx * dz + dy * dz);
    }
};