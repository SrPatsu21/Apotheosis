// Shadow ray through the BVH that is traversed in the shader.
//
// Needs, declared before this file is included: bvh.glsl (traceTLAS, RayHit)
// and lighting_resources.glsl (materials, textures).

// =========================================================
// Shadow ray
// =========================================================

vec4 traceShadowRay(
    vec3 origin,
    vec3 direction,
    float maxDistance,
    vec4 light
)
{
    const float rayEpsilon = 0.001;
    const uint maxHits = 16u;

    vec4 transmittedLight = light;

    for (uint hitIndex = 0u; hitIndex < maxHits; ++hitIndex)
    {
        RayHit hit;

        if (!traceTLAS(origin, direction, maxDistance, hit))
            return transmittedLight;

        MaterialGPU material = materials[hit.materialIndex];

        if (material.alphaMode == 1u)
            return vec4(0.0);

        vec4 baseColor =
            sampleMaterialTexture(material.baseColorTexture, hit.uv, direction) *
            material.baseColorFactor;

        float alpha = baseColor.a;

        if (material.alphaMode == 2u)
        {
            if (alpha >= material.alphaCutoff)
                return vec4(0.0);
        }

        if (material.alphaMode == 4u)
        {
            transmittedLight.rgb *= mix(vec3(1.0), baseColor.rgb, alpha);
            transmittedLight.a *= 1.0 - alpha;
        }

        float advance = hit.distance + rayEpsilon;

        origin += direction * advance;
        maxDistance -= advance;

        if (maxDistance <= 0.0)
            return transmittedLight;

        if (transmittedLight.a <= 0.00001)
            return vec4(0.0);
    }

    return transmittedLight;
}