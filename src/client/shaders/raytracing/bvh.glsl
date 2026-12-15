#ifndef BVH_GLSL
#define BVH_GLSL

// Requires GL_EXT_buffer_reference and GL_EXT_buffer_reference_uvec2

// =========================================================
// Types
// =========================================================

#ifndef BLAS_BVH_WIDTH
#error "BLAS_BVH_WIDTH must be defined"
#endif

#ifndef TLAS_BVH_WIDTH
#error "TLAS_BVH_WIDTH must be defined"
#endif

struct AABB
{
    vec4 boundsMin;
    vec4 boundsMax;
};

struct BLASNode
{
    AABB childBounds[BLAS_BVH_WIDTH];
    uint children[BLAS_BVH_WIDTH];
    uint leaf;
    uint childCount;
};

struct TLASNode
{
    AABB childBounds[TLAS_BVH_WIDTH];
    uint children[TLAS_BVH_WIDTH];
    uint leaf;
    uint childCount;
};

struct TLASInstance
{
    mat4 inverseTransform;

    uvec2 vertexAddress;
    uvec2 indexAddress;

    uint blasIndex;
    uint nodeOffset;
    uint nodeCount;
    uint instanceOffset;

    uint materialIndex;
    uint submeshIndex;
    uint userId;
    uint pad0;
};

struct BLASInstance
{
    uint firstTriangle;
    uint triangleCount;
};

struct RayHit
{
    float distance;
    uint materialIndex;
    vec2 uv;
};

// =========================================================
// Buffer references
// =========================================================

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

// =========================================================
// Acceleration structure buffers (set 0)
// =========================================================

layout(set = 0, binding = 1, std430)
readonly buffer BLASNodeBuffer
{
    BLASNode blasNodes[];
};

layout(set = 0, binding = 2, std430)
readonly buffer BLASInstanceBuffer
{
    BLASInstance blasInstances[];
};

layout(set = 0, binding = 3, std430)
readonly buffer TLASNodeBuffer
{
    TLASNode tlasNodes[];
};

layout(set = 0, binding = 4, std430)
readonly buffer TLASInstanceBuffer
{
    TLASInstance tlasInstances[];
};

// =========================================================
// Intersection helpers
// =========================================================

bool intersectAABB(
    vec3 origin,
    vec3 direction,
    vec3 boundsMin,
    vec3 boundsMax,
    float maxDistance
)
{
    vec3 invDirection = 1.0 / direction;

    vec3 t0 = (boundsMin - origin) * invDirection;
    vec3 t1 = (boundsMax - origin) * invDirection;

    vec3 tMin = min(t0, t1);
    vec3 tMax = max(t0, t1);

    float nearDistance = max(max(tMin.x, tMin.y), tMin.z);
    float farDistance  = min(min(tMax.x, tMax.y), tMax.z);

    return farDistance >= 0.0 &&
           nearDistance <= farDistance &&
           nearDistance <= maxDistance;
}

// Moller-Trumbore ray/triangle intersection.
bool intersectTriangle(
    vec3 origin,
    vec3 direction,
    vec3 v0,
    vec3 v1,
    vec3 v2,
    float maxDistance,
    out float hitDistance,
    out float hitU,
    out float hitV
)
{
    const float epsilon = 0.00001;

    vec3 edge1 = v1 - v0;
    vec3 edge2 = v2 - v0;

    vec3 p = cross(direction, edge2);
    float determinant = dot(edge1, p);

    if (abs(determinant) < epsilon)
        return false;

    float inverseDeterminant = 1.0 / determinant;

    vec3 s = origin - v0;
    float u = dot(s, p) * inverseDeterminant;

    if (u < 0.0 || u > 1.0)
        return false;

    vec3 q = cross(s, edge1);
    float v = dot(direction, q) * inverseDeterminant;

    if (v < 0.0 || u + v > 1.0)
        return false;

    float distance = dot(edge2, q) * inverseDeterminant;

    if (distance <= epsilon || distance >= maxDistance)
        return false;

    hitDistance = distance;
    hitU = u;
    hitV = v;

    return true;
}

// =========================================================
// Traversal
// =========================================================

const uint BVH_STACK_SIZE = 256u;

// Tests every triangle of one BLAS leaf entry and updates closestHit.
bool intersectBLASLeafEntry(
    TLASInstance tlasInstance,
    VertexBuffer vertices,
    IndexBuffer indices,
    uint leafChildValue,
    vec3 origin,
    vec3 direction,
    inout RayHit closestHit
)
{
    bool foundHit = false;

    BLASInstance instance =
        blasInstances[tlasInstance.instanceOffset + leafChildValue];

    for (uint triangle = 0u; triangle < instance.triangleCount; ++triangle)
    {
        uint indexOffset = (instance.firstTriangle + triangle) * 3u;

        uint index0 = indices.indices[indexOffset + 0u];
        uint index1 = indices.indices[indexOffset + 1u];
        uint index2 = indices.indices[indexOffset + 2u];

        vec3 v0 = loadVertexPosition(vertices, index0);
        vec3 v1 = loadVertexPosition(vertices, index1);
        vec3 v2 = loadVertexPosition(vertices, index2);

        float hitDistance;
        float hitU;
        float hitV;

        if (intersectTriangle(
                origin, direction,
                v0, v1, v2,
                closestHit.distance,
                hitDistance, hitU, hitV))
        {
            vec2 uv0 = loadVertexTexCoord(vertices, index0);
            vec2 uv1 = loadVertexTexCoord(vertices, index1);
            vec2 uv2 = loadVertexTexCoord(vertices, index2);

            float hitW = 1.0 - hitU - hitV;

            closestHit.distance      = hitDistance;
            closestHit.materialIndex = tlasInstance.materialIndex;
            closestHit.uv            = uv0 * hitW + uv1 * hitU + uv2 * hitV;

            foundHit = true;
        }
    }

    return foundHit;
}

// BLAS traversal (object space).
bool traceBLAS(
    TLASInstance tlasInstance,
    vec3 origin,
    vec3 direction,
    float maxDistance,
    out RayHit closestHit
)
{
    closestHit.distance = maxDistance;
    closestHit.materialIndex = 0u;
    closestHit.uv = vec2(0.0);

    if (tlasInstance.nodeCount == 0u)
        return false;

    bool foundHit = false;

    uint stack[BVH_STACK_SIZE];
    uint stackSize = 0u;

    stack[stackSize++] = 0u;

    VertexBuffer vertices = VertexBuffer(tlasInstance.vertexAddress);
    IndexBuffer indices = IndexBuffer(tlasInstance.indexAddress);

    while (stackSize > 0u)
    {
        uint localNodeIndex = stack[--stackSize];

        if (localNodeIndex >= tlasInstance.nodeCount)
            continue;

        const uint nodeIndex =
            tlasInstance.nodeOffset + localNodeIndex;

        const uint childCount =
            blasNodes[nodeIndex].childCount;

        // Leaf
        if (blasNodes[nodeIndex].leaf != 0u)
        {
            for (uint child = 0u; child < childCount; ++child)
            {
                if (!intersectAABB(
                        origin, direction,
                        blasNodes[nodeIndex].childBounds[child].boundsMin.xyz,
                        blasNodes[nodeIndex].childBounds[child].boundsMax.xyz,
                        closestHit.distance))
                {
                    continue;
                }

                if (intersectBLASLeafEntry(
                        tlasInstance, vertices, indices,
                        blasNodes[nodeIndex].children[child],
                        origin, direction, closestHit))
                {
                    foundHit = true;
                }
            }

            continue;
        }

        // Internal node
        for (uint child = 0u; child < childCount; ++child)
        {
            if (!intersectAABB(
                    origin, direction,
                    blasNodes[nodeIndex].childBounds[child].boundsMin.xyz,
                    blasNodes[nodeIndex].childBounds[child].boundsMax.xyz,
                    closestHit.distance))
            {
                continue;
            }

            if (stackSize >= BVH_STACK_SIZE)
                break;

            stack[stackSize++] = blasNodes[nodeIndex].children[child];
        }
    }

    return foundHit;
}

// Transforms the ray into instance space, traces the BLAS and
// updates closestHit with the world-space distance.
bool intersectTLASInstance(
    uint instanceIndex,
    vec3 origin,
    vec3 direction,
    inout RayHit closestHit
)
{
    TLASInstance instance = tlasInstances[instanceIndex];

    vec3 localOrigin =
        (instance.inverseTransform * vec4(origin, 1.0)).xyz;

    vec3 localDirectionRaw =
        (instance.inverseTransform * vec4(direction, 0.0)).xyz;

    float directionScale = length(localDirectionRaw);

    if (directionScale < 0.000001)
        return false;

    vec3 localDirection = localDirectionRaw / directionScale;
    float localMaxDistance = closestHit.distance * directionScale;

    RayHit localHit;

    if (!traceBLAS(instance, localOrigin, localDirection, localMaxDistance, localHit))
        return false;

    float worldDistance = localHit.distance / directionScale;

    if (worldDistance >= closestHit.distance)
        return false;

    closestHit.distance      = worldDistance;
    closestHit.materialIndex = localHit.materialIndex;
    closestHit.uv            = localHit.uv;

    return true;
}

// TLAS traversal (world space).
bool traceTLAS(
    vec3 origin,
    vec3 direction,
    float maxDistance,
    out RayHit closestHit
)
{
    closestHit.distance = maxDistance;
    closestHit.materialIndex = 0u;
    closestHit.uv = vec2(0.0);

    bool foundHit = false;

    uint stack[BVH_STACK_SIZE];
    uint stackSize = 0u;

    stack[stackSize++] = 0u;

    while (stackSize > 0u)
    {
        uint nodeIndex = stack[--stackSize];

        const uint childCount = tlasNodes[nodeIndex].childCount;

        // Leaf
        if (tlasNodes[nodeIndex].leaf != 0u)
        {
            for (uint child = 0u; child < childCount; ++child)
            {
                if (!intersectAABB(
                        origin, direction,
                        tlasNodes[nodeIndex].childBounds[child].boundsMin.xyz,
                        tlasNodes[nodeIndex].childBounds[child].boundsMax.xyz,
                        closestHit.distance))
                {
                    continue;
                }

                if (intersectTLASInstance(
                        tlasNodes[nodeIndex].children[child],
                        origin, direction, closestHit))
                {
                    foundHit = true;
                }
            }

            continue;
        }

        // Internal node
        for (uint child = 0u; child < childCount; ++child)
        {
            if (!intersectAABB(
                    origin, direction,
                    tlasNodes[nodeIndex].childBounds[child].boundsMin.xyz,
                    tlasNodes[nodeIndex].childBounds[child].boundsMax.xyz,
                    closestHit.distance))
            {
                continue;
            }

            if (stackSize >= BVH_STACK_SIZE)
                break;

            stack[stackSize++] = tlasNodes[nodeIndex].children[child];
        }
    }

    return foundHit;
}

#endif
