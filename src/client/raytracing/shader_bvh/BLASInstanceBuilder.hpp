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

    static constexpr uint32_t TRIANGLES_PER_PRIMITIVE = 4;

    using NodeType = DefaultBLASNode;
    using BuilderType = DefaultBLASBuilder;


    static void build(
        const std::vector<Vertex>& vertices,
        const std::vector<uint32_t>& indices,
        const std::vector<SubMesh>& subMeshes,
        std::vector<NodeType>& nodes,
        std::vector<BLASInstance>& instances
    );

private:

    static void buildPrimitives(
        const std::vector<Vertex>& vertices,
        const std::vector<uint32_t>& indices,
        const std::vector<SubMesh>& subMeshes,
        std::vector<PrimitiveRef>& primitives
    );

    static void buildInstances(
        const std::vector<PrimitiveRef>& primitives,
        std::vector<BLASInstance>& instances
    );
};