#pragma once

#include <cstdint>
#include <vector>

#include "common/accel/PrimitiveRef.hpp"
#include "common/accel/nodes/TLASInstance.hpp"
#include "common/accel/tlas/TLASBuildInput.hpp"

/**
 * Builds a TLAS from a list of placed BLASes.
 *
 * Header-only and templated on the tree builder (a BVHBuilder<Node, Policy>),
 * because the node width is chosen per target and common is built once.
 */
template<typename TBuilder>
class TLASInstanceBuilder
{
public:

    using NodeType = typename TBuilder::NodeType;

    /**
     * `instances` comes out in tree order, which is not the order of `inputs`
     * (the tree builder reorders them). Anything that has to be tied to an
     * instance must therefore travel inside TLASInstance (blasIndex,
     * submeshIndex, userId), not rely on the position in `inputs`.
     */
    static void build(
        const std::vector<TLASBuildInput>& inputs,
        std::vector<NodeType>& nodes,
        std::vector<TLASInstance>& instances
    )
    {
        nodes.clear();
        instances.clear();

        if (inputs.empty())
            return;

        std::vector<PrimitiveRef> primitives;
        primitives.reserve(inputs.size());

        for (uint32_t i = 0; i < static_cast<uint32_t>(inputs.size()); ++i)
        {
            PrimitiveRef primitive{};
            primitive.bounds = inputs[i].bounds;
            primitive.index = i;
            primitive.count = 1;

            primitives.emplace_back(primitive);
        }

        TBuilder::build(nodes, primitives);

        // The builder reordered `primitives`; the leaf entries of the tree
        // refer to positions in that order, so instances follow it too.
        instances.reserve(primitives.size());

        for (const PrimitiveRef& primitive : primitives)
        {
            const TLASBuildInput& input = inputs[primitive.index];

            TLASInstance instance{};
            instance.inverseTransform = input.inverseTransform;
            instance.blasIndex = input.blasIndex;
            instance.submeshIndex = input.submeshIndex;
            instance.userId = input.userId;

            instances.emplace_back(instance);
        }
    }
};