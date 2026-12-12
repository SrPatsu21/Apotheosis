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

    // GPU
    uint32_t nodeOffset = 0;
    uint32_t nodeCount = 0;
    uint32_t instanceOffset = 0;
    uint32_t instanceCount = 0;

    AABB getBounds() const
    {
        AABB bounds;
        bounds.reset();

        if (nodes.empty())
            return bounds;

        const auto& root = nodes[0];

        uint32_t childCount;
        #ifdef USE_BLAS_BVH8
        childCount = root.childCount;
        #else
        childCount = 2;
        #endif

        // Returned by value: the previous static AABB was shared by every call.
        // TODO: USE_BLAS_BVH8 is only correct for BLAS; TLAS has its own width macro.
        for (uint32_t i = 0u; i < childCount; ++i)
            bounds.expand(root.childBounds[i]);

        return bounds;
    }

    bool empty() const { return nodes.empty(); }
    void clear()
    {
        nodes.clear();
        instances.clear();
    }
};