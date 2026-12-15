#pragma once

#include <vector>

#include "common/geometry/AABB.hpp"

template<
    typename NodeType,
    typename InstanceType
>
struct AS
{
    std::vector<NodeType> nodes;
    std::vector<InstanceType> instances;
    uint32_t index = 0;
    AABB bounds;

    // GPU
    uint32_t nodeOffset = 0;
    uint32_t nodeCount = 0;
    uint32_t instanceOffset = 0;
    uint32_t instanceCount = 0;

    const AABB& getBounds() const { return bounds; }

    bool empty() const { return nodes.empty(); }
    void clear()
    {
        bounds.reset();

        nodes.clear();
        instances.clear();
    }
};