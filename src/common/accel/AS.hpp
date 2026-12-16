#pragma once

#include <cstdint>
#include <vector>

#include "common/geometry/AABB.hpp"

/**
 * A built acceleration structure: the tree and its leaf entries.
 *
 * Pure CPU data. Where it lives on the GPU (buffer offsets) is tracked by the
 * client, in the AccelerationStructureManager.
 */
template<
    typename NodeType,
    typename InstanceType
>
struct AS
{
    std::vector<NodeType> nodes;
    std::vector<InstanceType> instances;

    // Identifier chosen by whoever owns the structure (the manager).
    uint32_t index = 0;

    // Bounds of everything in the structure. Set by the builder, so it is
    // valid even when the root is a leaf.
    AABB bounds;

    const AABB& getBounds() const { return bounds; }

    bool empty() const { return nodes.empty(); }

    void clear()
    {
        bounds.reset();

        nodes.clear();
        instances.clear();
    }
};