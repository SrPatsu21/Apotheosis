// Lighting and main() of the deferred lighting pass.
//
// Needs, declared before this file is included: lighting_resources.glsl,
// fragUV / outColor, and traceShadowRay() (from the ray tracing variant).

// =========================================================
// Lighting
// =========================================================

vec3 calculateLighting(
    vec3 position,
    vec3 normal,
    vec3 albedo,
    bool twoSided
)
{
    vec3 lighting = vec3(0.0);

    for (uint i = 0u; i < lights.length(); ++i)
    {
        LightData light = lights[i];

        vec3 toLight = light.position - position;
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
            albedo *
            light.color *
            light.intensity *
            NdotL *
            attenuation *
            rangeFade *
            transmittedLight.rgb;
    }

    return lighting;
}

// =========================================================
// Main
// =========================================================

void main()
{
    ivec2 pixel = ivec2(gl_FragCoord.xy);
    int this_sample = gl_SampleID;

    vec3 lighting = vec3(0.0);

    // Opaque GBuffer
    vec4 positionSample = texelFetch(gPosition, pixel, this_sample);

    if (positionSample.a > 0.0)
    {
        vec3 normal = normalize(texelFetch(gNormal, pixel, this_sample).xyz);
        vec3 albedo = texelFetch(gAlbedo, pixel, this_sample).rgb;

        vec3 position =
            positionSample.xyz +
            ubo.cameraPosition.xyz;

        lighting = calculateLighting(position, normal, albedo, false);
    }

    // Transparent GBuffer
    vec4 transparentAlbedo = texelFetch(tgAlbedo, pixel, this_sample);

    if (transparentAlbedo.a > 0.0)
    {
        vec3 transparentPosition = texelFetch(tgPosition, pixel, this_sample).xyz + ubo.cameraPosition.xyz;
        vec3 transparentNormal   = normalize(texelFetch(tgNormal, pixel, this_sample).xyz);

        vec3 transparentLighting = calculateLighting(
            transparentPosition,
            transparentNormal,
            transparentAlbedo.rgb,
            true
        );

        lighting = mix(lighting, transparentLighting, transparentAlbedo.a);
    }

    outColor = vec4(lighting, 1.0);
}