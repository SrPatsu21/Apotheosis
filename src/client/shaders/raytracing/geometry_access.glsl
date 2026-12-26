#ifndef GEOMETRY_ACCESS_GLSL
#define GEOMETRY_ACCESS_GLSL

// Reads vertex and index data of a mesh through its device address.
// Requires GL_EXT_buffer_reference and GL_EXT_buffer_reference_uvec2 to be
// enabled by the including shader.

// Vertex layout in memory: 12 floats per vertex
// pos(3) + normal(3) + tangent(4) + texCoord(2)
layout(buffer_reference, std430)
readonly buffer VertexBuffer
{
    float data[];
};

layout(buffer_reference, std430)
readonly buffer IndexBuffer
{
    uint indices[];
};

vec3 loadVertexPosition(VertexBuffer vertices, uint vertexIndex)
{
    const uint base = vertexIndex * 12u;

    return vec3(
        vertices.data[base + 0u],
        vertices.data[base + 1u],
        vertices.data[base + 2u]
    );
}

vec2 loadVertexTexCoord(VertexBuffer vertices, uint vertexIndex)
{
    const uint base = vertexIndex * 12u;

    return vec2(
        vertices.data[base + 10u],
        vertices.data[base + 11u]
    );
}

#endif