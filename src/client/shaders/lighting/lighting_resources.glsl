// Everything the lighting pass reads, except the ray tracing structures.
// Included by the deferred_lighting*.frag.glsl entry points, before the ray
// tracing include (which needs `materials` and `textures` below).

layout(std140, set = 0, binding = 0) uniform UniformBufferGlobal
{
    mat4 view;
    mat4 proj;
    vec4 cameraPosition;
} ubo;

// =========================================================
// GBuffer
// =========================================================
//
// The geometry samples stay in these images. There is no resolved copy.
// sampler2DMS is a different type from sampler2D, so the multisample
// entry points define GEOMETRY_MULTISAMPLE before including this file.
// Depth is not sampled: coverage and position come from the color targets.
// GEOMETRY_SAMPLES is the count actually allocated (constant_id 1).

#ifdef GEOMETRY_MULTISAMPLE

layout(constant_id = 1) const uint GEOMETRY_SAMPLES = 2u;

// ---------------------------------------------------------
// Opaque GBuffer
// ---------------------------------------------------------
layout(set = 1, binding = 0) uniform sampler2DMS gPosition;
layout(set = 1, binding = 1) uniform sampler2DMS gNormal;
layout(set = 1, binding = 2) uniform sampler2DMS gAlbedo;
layout(set = 1, binding = 3) uniform sampler2DMS gMaterial;

// ---------------------------------------------------------
// Transparent GBuffer
// ---------------------------------------------------------
layout(set = 3, binding = 0) uniform sampler2DMS tgPosition;
layout(set = 3, binding = 1) uniform sampler2DMS tgNormal;
layout(set = 3, binding = 2) uniform sampler2DMS tgAlbedo;
layout(set = 3, binding = 3) uniform sampler2DMS tgMaterial;

#else

const uint GEOMETRY_SAMPLES = 1u;

// ---------------------------------------------------------
// Opaque GBuffer
// ---------------------------------------------------------
layout(set = 1, binding = 0) uniform sampler2D gPosition;
layout(set = 1, binding = 1) uniform sampler2D gNormal;
layout(set = 1, binding = 2) uniform sampler2D gAlbedo;
layout(set = 1, binding = 3) uniform sampler2D gMaterial;

// ---------------------------------------------------------
// Transparent GBuffer
// ---------------------------------------------------------
layout(set = 3, binding = 0) uniform sampler2D tgPosition;
layout(set = 3, binding = 1) uniform sampler2D tgNormal;
layout(set = 3, binding = 2) uniform sampler2D tgAlbedo;
layout(set = 3, binding = 3) uniform sampler2D tgMaterial;

#endif

#include "gbuffer_fetch.glsl"

// =========================================================
// Lights
// =========================================================

struct LightData
{
    vec3 position;
    float intensity;

    vec3 color;
    float radius;

    int type;
    float range;

    float pad0;
    float pad1;
};

layout(set = 2, binding = 0, std430)
readonly buffer LightBuffer
{
    LightData lights[];
};

// =========================================================
// Material
// =========================================================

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

layout(set = 4, binding = 0) readonly buffer MaterialBuffer
{
    MaterialGPU materials[];
};

layout(set = 4, binding = 1) uniform sampler2D textures[1024];
layout(set = 4, binding = 2) uniform samplerCube cubeTextures[1024];
layout(set = 4, binding = 3) uniform samplerCubeArray cubeArrayTextures[1024];

#include "material_sample.glsl"