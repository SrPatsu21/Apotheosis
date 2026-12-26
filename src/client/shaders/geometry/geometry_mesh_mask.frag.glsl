#version 450

#extension GL_GOOGLE_include_directive : require

layout(std140, set = 0, binding = 0) uniform UniformBufferGlobal
{
    mat4 view;
    mat4 proj;
    vec4 cameraPosition;
} ubo;

struct MaterialGPU
{
    vec4 baseColorFactor;

    float metallicFactor;
    float roughnessFactor;

    uint alphaMode;
    float alphaCutoff;

    uint baseColorTexture;
    uint normalTexture;
    uint metallicRoughnessTexture;

    uint doubleSided;
};

layout(set = 1, binding = 0) readonly buffer MaterialBuffer
{
    MaterialGPU materials[];
};

layout(set = 1, binding = 1) uniform sampler2D textures[1024];
layout(set = 1, binding = 2) uniform samplerCube cubeTextures[1024];
layout(set = 1, binding = 3) uniform samplerCubeArray cubeArrayTextures[1024];

#include "material_sample.glsl"

layout(push_constant) uniform MaterialPushConstant
{
    uint materialIndex;
} materialPush;

// --------------------------------------------------
// Vertex inputs
// --------------------------------------------------

layout(location = 0) in vec2 fragTexCoord;
layout(location = 1) in vec3 fragNormal;
layout(location = 2) in vec3 fragWorldPos;
layout(location = 3) in vec4 fragTangent;

// --------------------------------------------------
// Opaque GBuffer attachments
// --------------------------------------------------

layout(location = 0) out vec4 outPosition;
layout(location = 1) out vec4 outNormal;
layout(location = 2) out vec4 outAlbedo;
layout(location = 3) out vec4 outMaterial;

void main()
{
    MaterialGPU material = materials[materialPush.materialIndex];

    // Cubemap lookup direction: reflection of the view ray on the geometric normal.
    vec3 cubeDirection = reflect(
        normalize(fragWorldPos - ubo.cameraPosition.xyz),
        normalize(fragNormal)
    );

    // --------------------------------------------------
    // Albedo / Alpha test
    // --------------------------------------------------

    vec4 albedo =
        sampleMaterialTexture(
            material.baseColorTexture,
            fragTexCoord,
            cubeDirection
        ) *
        material.baseColorFactor;

    if (albedo.a < material.alphaCutoff)
        discard;

    // --------------------------------------------------
    // Normal map
    // --------------------------------------------------

    vec3 tangentNormal =
        sampleMaterialTexture(
            material.normalTexture,
            fragTexCoord,
            cubeDirection
        ).xyz * 2.0 - 1.0;

    vec3 N = normalize(fragNormal);

    vec3 T = normalize(fragTangent.xyz);

    T = normalize(T - N * dot(N, T));

    vec3 B = normalize(cross(N, T) * fragTangent.w);

    mat3 TBN = mat3(T, B, N);

    N = normalize(TBN * tangentNormal);

    // --------------------------------------------------
    // Metallic / Roughness
    // --------------------------------------------------

    vec4 mr =
        sampleMaterialTexture(
            material.metallicRoughnessTexture,
            fragTexCoord,
            cubeDirection
        );

    float metallic =
        mr.b *
        material.metallicFactor;

    float roughness =
        mr.g *
        material.roughnessFactor;

    // --------------------------------------------------
    // Opaque GBuffer
    // --------------------------------------------------

    outPosition =
        vec4(
            fragWorldPos - ubo.cameraPosition.xyz,
            1.0
        );

    outNormal = vec4(N, 1.0);

    outAlbedo = albedo;

    outMaterial =
        vec4(
            metallic,
            roughness,
            0.0,
            1.0
        );
}