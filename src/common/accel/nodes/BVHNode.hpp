#pragma once

#include <cstddef>
#include <cstdint>

#include "common/geometry/AABB.hpp"

constexpr uint32_t BVH_MIN_WIDTH = 2;
constexpr uint32_t BVH_MAX_WIDTH = 32;

static_assert(sizeof(AABB) == 32, "AABB must be two vec4 to match the GLSL AABB struct");

/**
 * BVH node with Width children (any width from 2 to 32).
 *
 * Must match the GLSL node structs in bvh.glsl (std430):
 *   AABB childBounds[Width]; uint children[Width]; uint leaf; uint childCount;
 * GLSL rounds the struct size up to a multiple of 16, which alignas(16)
 * reproduces here.
 *
 * Internal node: children[] are node indices (local to the structure).
 * Leaf node (leaf != 0): children[] are primitive indices and childBounds[]
 * hold the bounds of those primitives.
 * Slots at or beyond childCount are unused.
 */
template<uint32_t Width>
struct alignas(16) BVHNode
{
    static_assert(
        Width >= BVH_MIN_WIDTH && Width <= BVH_MAX_WIDTH,
        "BVH width must be between 2 and 32"
    );

    static constexpr uint32_t WIDTH = Width;

    AABB childBounds[Width];

    uint32_t children[Width];

    uint32_t leaf;
    uint32_t childCount;
};

/// Size of the GLSL node struct: (32 + 4) bytes per child + leaf + childCount,
/// rounded up to 16.
constexpr size_t bvhNodeGpuSize(uint32_t width)
{
    return (static_cast<size_t>(width) * 36 + 8 + 15) / 16 * 16;
}

template<uint32_t Width>
constexpr bool bvhNodeLayoutOk = sizeof(BVHNode<Width>) == bvhNodeGpuSize(Width);