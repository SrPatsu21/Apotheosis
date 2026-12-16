#pragma once

#include <cstdint>
#include <vector>

#include "common/accel/BVHUtils.hpp"

/**
 * Top-down BVH builder for any node width.
 *
 * The builder only knows the structure of the tree. How a range of primitives
 * is divided in two is decided by the split policy (MedianSplit, binned SAH,
 * ...). A node with more than WIDTH primitives gets exactly WIDTH children:
 * the largest range is split again and again until there are WIDTH ranges.
 * With WIDTH == 2 that is a plain binary build.
 *
 * Guarantees:
 *  - the root is node 0, and child node indices are local to `nodes`;
 *  - every subtree covers a contiguous range of `primitives` (they are
 *    reordered in place), which depth truncation will rely on;
 *  - every childBounds slot below childCount is filled, in leaves too.
 */
template<typename TNodeType, typename TSplitPolicy>
class BVHBuilder
{
public:

    using NodeType = TNodeType;
    using SplitPolicy = TSplitPolicy;

    static constexpr uint32_t WIDTH = NodeType::WIDTH;

    // TODO: A leaf holds at most WIDTH primitives because every primitive needs
    // a child slot. Whether a leaf should be that big depends on the case, and
    // this has to be decided by an algorithm, not by a constant. See also
    // TRIANGLES_PER_PRIMITIVE in BLASInstanceBuilder.
    static constexpr uint32_t MAX_LEAF_PRIMITIVES = WIDTH;

    template<typename PrimitiveType>
    static void build(
        std::vector<NodeType>& nodes,
        std::vector<PrimitiveType>& primitives
    );

private:

    template<typename PrimitiveType>
    static uint32_t emit(
        std::vector<NodeType>& nodes,
        std::vector<PrimitiveType>& primitives,
        uint32_t begin,
        uint32_t end
    );
};

template<typename NodeType, typename SplitPolicy>
template<typename PrimitiveType>
void BVHBuilder<NodeType, SplitPolicy>::build(
    std::vector<NodeType>& nodes,
    std::vector<PrimitiveType>& primitives
)
{
    nodes.clear();

    if (primitives.empty())
        return;

    emit(
        nodes,
        primitives,
        0u,
        static_cast<uint32_t>(primitives.size())
    );
}

// Recursion depth is the tree depth, which stays small because every split
// policy divides a range into non-empty parts and the median one is balanced.
template<typename NodeType, typename SplitPolicy>
template<typename PrimitiveType>
uint32_t BVHBuilder<NodeType, SplitPolicy>::emit(
    std::vector<NodeType>& nodes,
    std::vector<PrimitiveType>& primitives,
    uint32_t begin,
    uint32_t end
)
{
    const uint32_t nodeIndex = static_cast<uint32_t>(nodes.size());

    // Children are emitted after this, which can reallocate `nodes`, so the
    // node is built locally and stored at the end.
    nodes.emplace_back();

    NodeType node{};

    const uint32_t count = end - begin;

    // =====================================================
    // Leaf
    // =====================================================

    if (count <= MAX_LEAF_PRIMITIVES)
    {
        node.leaf = 1u;
        node.childCount = count;

        for (uint32_t i = 0u; i < count; ++i)
        {
            node.children[i] = begin + i;
            node.childBounds[i] = primitives[begin + i].getBounds();
        }

        nodes[nodeIndex] = node;

        return nodeIndex;
    }

    // =====================================================
    // Internal node: split into WIDTH ranges
    // =====================================================

    struct Range
    {
        uint32_t begin;
        uint32_t end;
    };

    Range ranges[WIDTH];
    uint32_t rangeCount = 1u;

    ranges[0] = { begin, end };

    // count > WIDTH, so there is always a range with at least two primitives
    // until WIDTH ranges exist.
    while (rangeCount < WIDTH)
    {
        uint32_t largest = 0u;

        for (uint32_t i = 1u; i < rangeCount; ++i)
        {
            if (ranges[i].end - ranges[i].begin >
                ranges[largest].end - ranges[largest].begin)
            {
                largest = i;
            }
        }

        const Range range = ranges[largest];

        const uint32_t mid = SplitPolicy::split(
            primitives,
            range.begin,
            range.end
        );

        ranges[largest] = { range.begin, mid };
        ranges[rangeCount++] = { mid, range.end };
    }

    node.leaf = 0u;
    node.childCount = rangeCount;

    for (uint32_t i = 0u; i < rangeCount; ++i)
    {
        node.childBounds[i] =
            BVHUtils::computeBounds(
                primitives,
                ranges[i].begin,
                ranges[i].end
            );

        node.children[i] =
            emit(
                nodes,
                primitives,
                ranges[i].begin,
                ranges[i].end
            );
    }

    nodes[nodeIndex] = node;

    return nodeIndex;
}