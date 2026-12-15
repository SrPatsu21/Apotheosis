#pragma once

#include <vector>

#include "common/accel/config/accelerationStructureConfig.hpp"

#include "common/accel/nodes/BLASInstance.hpp"
#include "common/accel/PrimitiveRef.hpp"
#include "common/accel/builders/BVHBuilder.hpp"
#include "../../resources/mesh/Mesh.hpp"

class BLASInstanceBuilder
{
public:

    // TODO: Triangles per primitive (and so the effective leaf size) is a constant
    // here, but the right value depends on the case. Replace it with an algorithm
    // that decides it per mesh. See MAX_LEAF_PRIMITIVES in BVHBuilder.
    static constexpr uint32_t TRIANGLES_PER_PRIMITIVE = 4;

    using NodeType = DefaultBLASNode;
    using BuilderType = DefaultBLASBuilder;


    static void build(
        const std::vector<Vertex>& vertices,
        const std::vector<uint32_t>& indices,
        const SubMesh& subMesh,
        std::vector<NodeType>& nodes,
        std::vector<BLASInstance>& instances,
        AABB& bounds
    );

private:

    // The whole BLAS belongs to a single submesh, so a primitive can never
    // mix materials. The material itself lives in TLASInstance.
    static void buildPrimitives(
        const std::vector<Vertex>& vertices,
        const std::vector<uint32_t>& indices,
        const SubMesh& subMesh,
        std::vector<PrimitiveRef>& primitives
    );

    static void buildInstances(
        const std::vector<PrimitiveRef>& primitives,
        std::vector<BLASInstance>& instances
    );
};