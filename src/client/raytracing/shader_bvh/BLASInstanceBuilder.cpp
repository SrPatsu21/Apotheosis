#include "BLASInstanceBuilder.hpp"

#include <cstdint>

#include "common/accel/config/accelerationStructureConfig.hpp"

#include "common/accel/nodes/BVHNode.hpp"
#include "common/accel/nodes/BLASInstance.hpp"
#include "common/accel/PrimitiveRef.hpp"
#include "common/accel/builders/BVHBuilder.hpp"
#include "common/accel/BVHUtils.hpp"

void BLASInstanceBuilder::build(
    const std::vector<Vertex>& vertices,
    const std::vector<uint32_t>& indices,
    const SubMesh& subMesh,
    std::vector<NodeType>& nodes,
    std::vector<BLASInstance>& instances,
    AABB& bounds
)
{
    bounds.reset();
    nodes.clear();
    instances.clear();

    std::vector<PrimitiveRef> primitives;

    buildPrimitives(
        vertices,
        indices,
        subMesh,
        primitives
    );

    if (primitives.empty())
    {
        primitives.clear();
        return;
    }

    bounds = BVHUtils::computeBounds(
        primitives,
        0,
        static_cast<uint32_t>(primitives.size())
    );

    BuilderType::build(
        nodes,
        primitives
    );

    buildInstances(
        primitives,
        instances
    );

    primitives.clear();
}

void BLASInstanceBuilder::buildPrimitives(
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

    // The whole BLAS belongs to a single submesh, so every primitive
    // inherits exactly one materialIndex.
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

        for (
            uint32_t triangle = 0;
            triangle < trianglesInPrimitive;
            ++triangle
        )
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

void BLASInstanceBuilder::buildInstances(
    const std::vector<PrimitiveRef>& primitives,
    std::vector<BLASInstance>& instances
)
{
    instances.clear();

    if (primitives.empty())
        return;

    instances.reserve(
        primitives.size()
    );

    for (const PrimitiveRef& primitive : primitives)
    {
        BLASInstance instance{};
        instance.firstTriangle = primitive.index;
        instance.triangleCount = primitive.count;

        instances.emplace_back(
            instance
        );
    }
}