#version 450

#extension GL_GOOGLE_include_directive : require
#extension GL_EXT_buffer_reference_uvec2 : require
#extension GL_EXT_buffer_reference : require

#define GEOMETRY_MULTISAMPLE 1
#define LIGHT_MULTISAMPLE 1

layout(location = 0) in vec2 fragUV;

// Resources shared by every variant of the lighting pass
#include "lighting/lighting_resources.glsl"

// Ray tracing: BVH built on the CPU and traversed in this shader.
// Provides traceShadowRay().
#include "raytracing/bvh.glsl"
#include "raytracing/shadow_bvh.glsl"

// Lighting and main(), which call traceShadowRay()
#include "lighting/lighting_main.glsl"
