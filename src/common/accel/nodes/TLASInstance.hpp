#pragma once

#include "common/geometry/AABB.hpp"
#include <cstdint>

constexpr uint32_t INVALID_USER_ID = 0xFFFFFFFFu;

struct TLASInstance
{
    glm::mat4 inverseTransform; //64

    uint64_t vertexAddress; //8
    uint64_t indexAddress; //8

    uint32_t blasIndex; //4
    uint32_t nodeOffset; //4
    uint32_t nodeCount; //4
    uint32_t instanceOffset; //4

    uint32_t materialIndex; //4
    uint32_t submeshIndex; //4, which submesh of the asset this entry is
    uint32_t userId; //4, owner chosen by the caller (entity id on the server)
    uint32_t pad0; //4
}; //112

static_assert(sizeof(TLASInstance) == 112, "TLASInstance must match the GLSL std430 layout");