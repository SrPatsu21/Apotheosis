// Lighting and main() of the deferred lighting pass.
//
// Needs, declared before this file is included: lighting_resources.glsl,
// fragUV, and traceShadowRay() (from the ray tracing variant).
//
// SHADOW_STRIDE is a specialization constant (constant_id 0). The
// lighting image has one texel per stride-by-stride screen block, and
// this pass renders that image, so the rasterizer launches one thread
// per texel. gl_FragCoord is the texel; the ray reads the GBuffer pixel
// at texel * stride.
//
// Each target stores the light that reached the surface, without albedo.
// Alpha is the traced geometry sample plus one. Zero means this texel
// had no covered sample. The composite pass spreads the texel across
// its screen block.

layout(constant_id = 0) const uint SHADOW_STRIDE = 1u;

#ifdef LIGHT_MULTISAMPLE
layout(constant_id = 2) const uint LIGHT_SAMPLES = 2u;
#else
const uint LIGHT_SAMPLES = 1u;
#endif

layout(location = 0) out vec4 outOpaqueLight;
layout(location = 1) out vec4 outTransparentLight;

// =========================================================
// Lighting
// =========================================================

vec3 calculateLighting(
    vec3 position,
    vec3 normal,
    bool twoSided
)
{
    vec3 lighting = vec3(0.0);

    for (uint i = 0u; i < lights.length(); ++i)
    {
        LightData light = lights[i];

        vec3 lightPosition = light.position;

        // Extra light samples aim across the light's radius so the
        // average is a soft shadow instead of the same ray repeated.
#ifdef LIGHT_MULTISAMPLE
        if (LIGHT_SAMPLES > 1u && light.radius > 0.0)
        {
            vec3 toCenter = light.position - position;
            float centerLen2 = dot(toCenter, toCenter);

            if (centerLen2 > 0.000001)
            {
                vec3 centerDir = toCenter * inversesqrt(centerLen2);
                vec3 helper = abs(centerDir.y) < 0.95
                    ? vec3(0.0, 1.0, 0.0)
                    : vec3(1.0, 0.0, 0.0);
                vec3 tangent = normalize(cross(helper, centerDir));
                vec3 bitangent = cross(centerDir, tangent);

                float sampleIndex = float(gl_SampleID) + 0.5;
                float radiusScale = sqrt(sampleIndex / float(LIGHT_SAMPLES));
                float angle = sampleIndex * 2.39996323;
                vec2 disk = radiusScale * vec2(cos(angle), sin(angle));

                lightPosition +=
                    (tangent * disk.x + bitangent * disk.y) * light.radius;
            }
        }
#endif

        vec3 toLight = lightPosition - position;
        float distanceSq = dot(toLight, toLight);
        float rangeSq = light.range * light.range;

        if (distanceSq > rangeSq)
            continue;

        if (distanceSq < 0.000001)
            continue;

        float distanceToLight = sqrt(distanceSq);
        vec3 lightDirection = toLight / distanceToLight;

        // Two-sided lighting: flip the normal when facing away from the light
        vec3 shadingNormal = normal;
        float NdotL = dot(shadingNormal, lightDirection);

        if (twoSided)
        {
            if (NdotL < 0.0)
            {
                shadingNormal = -shadingNormal;
                NdotL = -NdotL;
            }
        }
        else
        {
            if (NdotL <= 0.0)
                continue;
        }

        const float shadowBias = 0.01;

        vec3 shadowOrigin = position + shadingNormal * shadowBias;

        vec4 transmittedLight = traceShadowRay(
            shadowOrigin,
            lightDirection,
            distanceToLight - shadowBias,
            vec4(1.0)
        );

        if (transmittedLight.a <= 0.00001)
            continue;

        float attenuation = 1.0 / max(distanceSq, 0.01);
        float rangeFade = 1.0 - smoothstep(0.0, light.range, distanceToLight);

        lighting +=
            light.color *
            light.intensity *
            NdotL *
            attenuation *
            rangeFade *
            transmittedLight.rgb;
    }

    return lighting;
}

// First covered sample. Position alpha is 1 where geometry wrote the sample.
int coveredSample(ivec2 pixel, bool transparentLayer)
{
    for (uint s = 0u; s < GEOMETRY_SAMPLES; ++s)
    {
        vec4 position = transparentLayer
            ? fetchTGPosition(pixel, int(s))
            : fetchGPosition(pixel, int(s));

        if (position.a > 0.0)
            return int(s);
    }

    return -1;
}

// Geometry sample this light sample is responsible for.
int geometrySampleForLight(ivec2 pixel, bool transparentLayer)
{
#ifdef LIGHT_MULTISAMPLE
    int geometrySample = 0;

    if (GEOMETRY_SAMPLES > 1u)
    {
        geometrySample =
            int(gl_SampleID) * int(GEOMETRY_SAMPLES) / int(LIGHT_SAMPLES);

        if (geometrySample >= int(GEOMETRY_SAMPLES))
            geometrySample = int(GEOMETRY_SAMPLES) - 1;
        if (geometrySample < 0)
            geometrySample = 0;
    }

    vec4 position = transparentLayer
        ? fetchTGPosition(pixel, geometrySample)
        : fetchGPosition(pixel, geometrySample);

    if (position.a > 0.0)
        return geometrySample;

    return -1;
#else
    return coveredSample(pixel, transparentLayer);
#endif
}

// =========================================================
// Main
// =========================================================

void main()
{
    // gl_FragCoord is a lighting texel. The GBuffer stays at screen size.
    int stride = int(SHADOW_STRIDE);
    if (stride < 1)
        stride = 1;

    ivec2 gSize = gbufferSize();
    ivec2 pixel = clamp(
        ivec2(gl_FragCoord.xy) * stride,
        ivec2(0),
        gSize - ivec2(1)
    );

    outOpaqueLight = vec4(0.0);
    outTransparentLight = vec4(0.0);

    // ---------------------------------------------------------
    // Opaque GBuffer -> outOpaqueLight
    // ---------------------------------------------------------
    int opaqueSample = geometrySampleForLight(pixel, false);

    if (opaqueSample >= 0)
    {
        vec4 positionSample = fetchGPosition(pixel, opaqueSample);
        vec3 normal = normalize(fetchGNormal(pixel, opaqueSample).xyz);
        vec3 position = positionSample.xyz + ubo.cameraPosition.xyz;

        outOpaqueLight = vec4(
            calculateLighting(position, normal, false),
            float(opaqueSample + 1)
        );
    }

    // ---------------------------------------------------------
    // Transparent GBuffer -> outTransparentLight
    // ---------------------------------------------------------
    int transparentSample = geometrySampleForLight(pixel, true);

    if (transparentSample >= 0)
    {
        vec4 positionSample = fetchTGPosition(pixel, transparentSample);
        vec3 normal = normalize(fetchTGNormal(pixel, transparentSample).xyz);
        vec3 position = positionSample.xyz + ubo.cameraPosition.xyz;

        outTransparentLight = vec4(
            calculateLighting(position, normal, true),
            float(transparentSample + 1)
        );
    }
}
