// Shadow ray through the hardware acceleration structure (ray query).
//
// Needs, declared before this file is included: lighting_resources.glsl
// (materials, textures) and GL_EXT_ray_query.

#include "raytracing/geometry_access.glsl"

layout(set = 0, binding = 1) uniform accelerationStructureEXT topLevelAS;

// One entry per instance of the TLAS, indexed by the instance custom index.
// Must match HardwareInstanceMetadata in HardwareRtTypes.hpp (std430).
struct InstanceMetadata
{
    uvec2 vertexAddress;
    uvec2 indexAddress;

    uint materialIndex;
    uint firstTriangle;

    uvec2 pad;
};

layout(set = 0, binding = 2, std430)
readonly buffer InstanceMetadataBuffer
{
    InstanceMetadata instanceMetadata[];
};

// Texture coordinate at a point of a triangle.
// `triangle` is the index of the triangle in the whole index buffer.
vec2 loadHitUV(
    InstanceMetadata metadata,
    uint triangle,
    vec2 barycentrics
)
{
    VertexBuffer vertices = VertexBuffer(metadata.vertexAddress);
    IndexBuffer indices = IndexBuffer(metadata.indexAddress);

    const uint base = triangle * 3u;

    vec2 uv0 = loadVertexTexCoord(vertices, indices.indices[base + 0u]);
    vec2 uv1 = loadVertexTexCoord(vertices, indices.indices[base + 1u]);
    vec2 uv2 = loadVertexTexCoord(vertices, indices.indices[base + 2u]);

    float w = 1.0 - barycentrics.x - barycentrics.y;

    return uv0 * w + uv1 * barycentrics.x + uv2 * barycentrics.y;
}

// =========================================================
// Shadow ray
// =========================================================
//
// A single query walks every triangle the ray crosses. Opaque and alpha-tested
// materials stop the light; blended ones tint and dim it and the walk goes on.
// Same result as the shader BVH version, without restarting the ray.

vec4 traceShadowRay(
    vec3 origin,
    vec3 direction,
    float maxDistance,
    vec4 light
)
{
    const float rayEpsilon = 0.001;

    if (maxDistance <= rayEpsilon)
        return light;

    vec4 transmittedLight = light;

    rayQueryEXT query;

    rayQueryInitializeEXT(
        query,
        topLevelAS,
        gl_RayFlagsNoneEXT,
        0xFF,
        origin,
        rayEpsilon,
        direction,
        maxDistance
    );

    while (rayQueryProceedEXT(query))
    {
        if (rayQueryGetIntersectionTypeEXT(query, false) !=
            gl_RayQueryCandidateIntersectionTriangleEXT)
        {
            continue;
        }

        const uint instanceIndex =
            uint(rayQueryGetIntersectionInstanceCustomIndexEXT(query, false));

        InstanceMetadata metadata = instanceMetadata[instanceIndex];

        MaterialGPU material = materials[metadata.materialIndex];

        // Opaque: the light does not get through.
        if (material.alphaMode == 1u)
            return vec4(0.0);

        const uint triangle =
            metadata.firstTriangle +
            uint(rayQueryGetIntersectionPrimitiveIndexEXT(query, false));

        vec2 uv = loadHitUV(
            metadata,
            triangle,
            rayQueryGetIntersectionBarycentricsEXT(query, false)
        );

        // Explicit level: the derivatives are undefined inside this loop.
        vec4 baseColor =
            sampleMaterialTextureLod(material.baseColorTexture, uv, direction, 0.0) *
            material.baseColorFactor;

        float alpha = baseColor.a;

        // Alpha test
        if (material.alphaMode == 2u)
        {
            if (alpha >= material.alphaCutoff)
                return vec4(0.0);
        }

        // Blend
        if (material.alphaMode == 4u)
        {
            transmittedLight.rgb *= mix(vec3(1.0), baseColor.rgb, alpha);
            transmittedLight.a *= 1.0 - alpha;

            if (transmittedLight.a <= 0.00001)
                return vec4(0.0);
        }
    }

    return transmittedLight;
}