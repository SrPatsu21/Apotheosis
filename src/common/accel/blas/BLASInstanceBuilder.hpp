#pragma once

#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <vector>

#include "common/accel/BVHUtils.hpp"
#include "common/accel/PrimitiveRef.hpp"
#include "common/accel/nodes/BLASInstance.hpp"
#include "common/geometry/SubMesh.hpp"
#include "common/geometry/Vertex.hpp"

/**
 * Builds the BLAS of one submesh.
 *
 * Header-only and templated on the tree builder (a BVHBuilder<Node, Policy>),
 * because the node width is chosen per target and common is built once.
 */
template<typename TBuilder>
class BLASInstanceBuilder
{
public:

    using NodeType = typename TBuilder::NodeType;

    // TODO: Triangles per primitive (and so the effective leaf size) is a constant
    // here, but the right value depends on the case. Replace it with an algorithm
    // that decides it per mesh. See MAX_LEAF_PRIMITIVES in BVHBuilder.
    static constexpr uint32_t TRIANGLES_PER_PRIMITIVE = 4;

    static void build(
        const std::vector<Vertex>& vertices,
        const std::vector<uint32_t>& indices,
        const SubMesh& subMesh,
        std::vector<NodeType>& nodes,
        std::vector<BLASInstance>& instances,
        AABB& bounds
    )
    {
        nodes.clear();
        instances.clear();
        bounds.reset();

        std::vector<PrimitiveRef> primitives;

        buildPrimitives(vertices, indices, subMesh, primitives);

        if (primitives.empty())
            return;

        // Computed before the builder reorders the primitives; the union does
        // not depend on the order.
        bounds = BVHUtils::computeBounds(
            primitives,
            0,
            static_cast<uint32_t>(primitives.size())
        );

        TBuilder::build(nodes, primitives);

        buildInstances(primitives, instances);
    }

private:

    // The whole BLAS belongs to a single submesh, so a primitive can never
    // mix materials. The material itself lives in the TLAS entry.
    static void buildPrimitives(
        const std::vector<Vertex>& vertices,
        const std::vector<uint32_t>& indices,
        const SubMesh& subMesh,
        std::vector<PrimitiveRef>& primitives
    )
    {
        primitives.clear();

        // Indices are global and the shader ignores vertexOffset.
        if (subMesh.vertexOffset != 0)
            throw std::runtime_error("BLASInstanceBuilder: SubMesh.vertexOffset must be 0");

        const uint32_t triangleCount = subMesh.indexCount / 3;

        for (
            uint32_t triangleStart = 0;
            triangleStart < triangleCount;
            triangleStart += TRIANGLES_PER_PRIMITIVE
        )
        {
            const uint32_t trianglesInPrimitive =
                std::min(
                    TRIANGLES_PER_PRIMITIVE,
                    triangleCount - triangleStart
                );

            AABB bounds;
            bounds.reset();

            for (uint32_t triangle = 0; triangle < trianglesInPrimitive; ++triangle)
            {
                const uint32_t indexOffset =
                    subMesh.firstIndex + (triangleStart + triangle) * 3;

                bounds.expand(vertices[indices[indexOffset + 0]].pos);
                bounds.expand(vertices[indices[indexOffset + 1]].pos);
                bounds.expand(vertices[indices[indexOffset + 2]].pos);
            }

            PrimitiveRef primitive{};
            primitive.bounds = bounds;
            primitive.index = subMesh.firstIndex / 3 + triangleStart;
            primitive.count = trianglesInPrimitive;

            primitives.emplace_back(primitive);
        }
    }

    static void buildInstances(
        const std::vector<PrimitiveRef>& primitives,
        std::vector<BLASInstance>& instances
    )
    {
        instances.clear();
        instances.reserve(primitives.size());

        for (const PrimitiveRef& primitive : primitives)
        {
            BLASInstance instance{};
            instance.firstTriangle = primitive.index;
            instance.triangleCount = primitive.count;

            instances.emplace_back(instance);
        }
    }
};