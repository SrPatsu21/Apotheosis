#pragma once

#include <cstdint>

struct BLASInstance
{
    uint32_t firstTriangle; //4
    uint32_t triangleCount; //4
}; //8

static_assert(sizeof(BLASInstance) == 8, "BLASInstance must match the GLSL std430 layout");