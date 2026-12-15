#pragma once

#include <glm/glm.hpp>

/**
 * Plain vertex data. No Vulkan: the vertex-input description lives in
 * client/resources/mesh/VertexLayout.hpp.
 *
 * The memory layout is read directly by the GPU (vertex input and
 * bvh.glsl, which reads 12 floats per vertex), so it must not change
 * without updating both.
 */
struct Vertex
{
    glm::vec3 pos;
    glm::vec3 normal;
    glm::vec4 tangent; // xyz + w (handedness)
    glm::vec2 texCoord;

    Vertex(
        const glm::vec3 pos,
        glm::vec3 normal,
        glm::vec4 tangent,
        glm::vec2 texCoord
    ) :
        pos(pos),
        normal(normal),
        tangent(tangent),
        texCoord(texCoord)
    {}
};

static_assert(
    sizeof(Vertex) == 12 * sizeof(float),
    "Vertex must be 12 tightly packed floats (pos 3, normal 3, tangent 4, uv 2)"
);