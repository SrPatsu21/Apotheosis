// Reconstructs a shaded color from the light that reached each surface
// and from the geometry samples still stored in the GBuffer.
//
// Set 0: light images, one texel per stride-by-stride screen block.
// Alpha is the traced geometry sample plus one. Zero means that texel
// had no covered sample.
// Set 1: opaque GBuffer. Set 2: transparent GBuffer.
// SHADOW_STRIDE matches the lighting pass (constant_id 0).
// GEOMETRY_MULTISAMPLE selects sampler2DMS for the GBuffer and constant_id 1.
// LIGHT_MULTISAMPLE selects sampler2DMS for the light and constant_id 2.

layout(constant_id = 0) const uint SHADOW_STRIDE = 1u;

// ---------------------------------------------------------
// LIGHT MULTISAMPLE
// ---------------------------------------------------------
#ifdef LIGHT_MULTISAMPLE

layout(constant_id = 2) const uint LIGHT_SAMPLES = 2u;

// Opaque light
layout(set = 0, binding = 0) uniform sampler2DMS opaqueLight;

// Transparent light
layout(set = 0, binding = 1) uniform sampler2DMS transparentLight;

#else

const uint LIGHT_SAMPLES = 1u;

// Opaque light
layout(set = 0, binding = 0) uniform sampler2D opaqueLight;

// Transparent light
layout(set = 0, binding = 1) uniform sampler2D transparentLight;

#endif

// ---------------------------------------------------------
// GEOMETRY MULTISAMPLE
// ---------------------------------------------------------
#ifdef GEOMETRY_MULTISAMPLE

layout(constant_id = 1) const uint GEOMETRY_SAMPLES = 2u;

// Opaque GBuffer
layout(set = 1, binding = 0) uniform sampler2DMS gPosition;
layout(set = 1, binding = 1) uniform sampler2DMS gNormal;
layout(set = 1, binding = 2) uniform sampler2DMS gAlbedo;
layout(set = 1, binding = 3) uniform sampler2DMS gMaterial;

// Transparent GBuffer
layout(set = 2, binding = 0) uniform sampler2DMS tgPosition;
layout(set = 2, binding = 1) uniform sampler2DMS tgNormal;
layout(set = 2, binding = 2) uniform sampler2DMS tgAlbedo;
layout(set = 2, binding = 3) uniform sampler2DMS tgMaterial;

#else

const uint GEOMETRY_SAMPLES = 1u;

// Opaque GBuffer
layout(set = 1, binding = 0) uniform sampler2D gPosition;
layout(set = 1, binding = 1) uniform sampler2D gNormal;
layout(set = 1, binding = 2) uniform sampler2D gAlbedo;
layout(set = 1, binding = 3) uniform sampler2D gMaterial;

// Transparent GBuffer
layout(set = 2, binding = 0) uniform sampler2D tgPosition;
layout(set = 2, binding = 1) uniform sampler2D tgNormal;
layout(set = 2, binding = 2) uniform sampler2D tgAlbedo;
layout(set = 2, binding = 3) uniform sampler2D tgMaterial;

#endif

#include "gbuffer_fetch.glsl"

layout(location = 0) out vec4 outColor;

int tracedSample(vec4 lightTap)
{
    int traced = int(lightTap.a + 0.5) - 1;

    if (traced < 0 || uint(traced) >= GEOMETRY_SAMPLES)
        return -1;

    return traced;
}

vec4 layerPosition(ivec2 pixel, int sampleIndex, bool transparentLayer)
{
    return transparentLayer
        ? fetchTGPosition(pixel, sampleIndex)
        : fetchGPosition(pixel, sampleIndex);
}

vec4 layerNormal(ivec2 pixel, int sampleIndex, bool transparentLayer)
{
    return transparentLayer
        ? fetchTGNormal(pixel, sampleIndex)
        : fetchGNormal(pixel, sampleIndex);
}

// Position is camera-relative RGBA16F. A few ulps of the view distance
// is the thickness of one face. Travel along the face is not an error:
// one stride cell on the horizon covers a long stretch of the same plane.
float surfaceThickness(vec3 destPos)
{
    return max(length(destPos), 1.0) * (4.0 / 1024.0);
}

float planeDistance(vec3 destPos, vec3 tracedPos, vec3 tracedNormal)
{
    return abs(dot(destPos - tracedPos, tracedNormal));
}

// Same face. The other side of a cube fails the normal test, and a
// surface in front of this plane fails the thickness test.
bool sameSurface(
    ivec2 pixel,
    int traced,
    vec3 destPos,
    vec3 destNormal,
    bool transparentLayer
)
{
    vec4 tracedPosition = layerPosition(pixel, traced, transparentLayer);

    if (tracedPosition.a <= 0.0)
        return false;

    vec3 tracedNormal = layerNormal(pixel, traced, transparentLayer).xyz;
    float normalLen2 = dot(tracedNormal, tracedNormal);

    if (normalLen2 < 0.00000001)
        return false;

    tracedNormal *= inversesqrt(normalLen2);

    if (dot(destNormal, tracedNormal) < 0.97)
        return false;

    return planeDistance(destPos, tracedPosition.xyz, tracedNormal)
        < surfaceThickness(destPos);
}

#ifdef LIGHT_MULTISAMPLE

vec4 fetchLightTap(ivec2 pixel, int lightSample, bool transparentLayer)
{
    return transparentLayer
        ? texelFetch(transparentLight, pixel, lightSample)
        : texelFetch(opaqueLight, pixel, lightSample);
}

ivec2 lightImageSize()
{
    return textureSize(opaqueLight);
}

#else

vec4 fetchLightTap(ivec2 pixel, int lightSample, bool transparentLayer)
{
    return transparentLayer
        ? texelFetch(transparentLight, pixel, lightSample * 0)
        : texelFetch(opaqueLight, pixel, lightSample * 0);
}

ivec2 lightImageSize()
{
    return textureSize(opaqueLight, 0);
}

#endif

int shadowStride()
{
    int stride = int(SHADOW_STRIDE);
    return stride < 1 ? 1 : stride;
}

// Lighting texel (i, j) is the ray for screen pixel (i, j) * stride.
ivec2 screenPixelForLight(ivec2 lightTexel)
{
    ivec2 gSize = gbufferSize();
    return clamp(lightTexel * shadowStride(), ivec2(0), gSize - ivec2(1));
}

ivec2 lightTexelForScreen(ivec2 screenPixel)
{
    ivec2 size = lightImageSize();
    return clamp(screenPixel / shadowStride(), ivec2(0), size - ivec2(1));
}

// Average of the light samples that hit this surface. One sample is
// the single stored ray. lightTexel is a coordinate in the lighting image.
vec4 combinedLight(
    ivec2 lightTexel,
    int geometrySample,
    vec3 destPos,
    vec3 destNormal,
    bool transparentLayer
)
{
    ivec2 gbufferPixel = screenPixelForLight(lightTexel);
    vec3 sum = vec3(0.0);
    float weight = 0.0;
    int representative = -1;

    for (uint i = 0u; i < LIGHT_SAMPLES; ++i)
    {
        vec4 tap = fetchLightTap(lightTexel, int(i), transparentLayer);
        int traced = tracedSample(tap);

        if (traced < 0)
            continue;

        bool matches = traced == geometrySample;

        if (!matches)
        {
            matches = sameSurface(
                gbufferPixel,
                traced,
                destPos,
                destNormal,
                transparentLayer
            );
        }

        if (!matches)
            continue;

        sum += tap.rgb;
        weight += 1.0;
        representative = traced;
    }

    if (weight <= 0.0)
        return vec4(0.0);

    return vec4(sum / weight, float(representative + 1));
}

void accumulateTap(
    ivec2 lightTexel,
    int geometrySample,
    vec3 destPos,
    vec3 destNormal,
    bool transparentLayer,
    float extraWeight,
    inout vec3 sum,
    inout float weightSum,
    inout vec3 bestRgb,
    inout float bestDot
)
{
    ivec2 size = lightImageSize();
    ivec2 tap = clamp(lightTexel, ivec2(0), size - ivec2(1));
    ivec2 gbufferPixel = screenPixelForLight(tap);

    vec4 lightTap = combinedLight(
        tap,
        geometrySample,
        destPos,
        destNormal,
        transparentLayer
    );
    int traced = tracedSample(lightTap);

    if (traced < 0)
        return;

    vec4 tracedPosition = layerPosition(gbufferPixel, traced, transparentLayer);

    if (tracedPosition.a <= 0.0)
        return;

    vec3 tracedNormal = layerNormal(gbufferPixel, traced, transparentLayer).xyz;
    float normalLen2 = dot(tracedNormal, tracedNormal);

    if (normalLen2 < 0.00000001)
        return;

    tracedNormal *= inversesqrt(normalLen2);

    float normalDot = max(dot(destNormal, tracedNormal), 0.0);
    float thickness = surfaceThickness(destPos);
    float plane = planeDistance(destPos, tracedPosition.xyz, tracedNormal);

    if (plane < thickness * 3.0 && normalDot > bestDot)
    {
        bestDot = normalDot;
        bestRgb = lightTap.rgb;
    }

    float positionWeight = exp(-(plane * plane) / (thickness * thickness));
    float normalWeight = pow(normalDot, 32.0);
    float weight = extraWeight * normalWeight * positionWeight;

    sum += lightTap.rgb * weight;
    weightSum += weight;
}

vec3 gatherLight(
    ivec2 pixel,
    int sampleIndex,
    bool transparentLayer
)
{
    vec3 destPos = layerPosition(pixel, sampleIndex, transparentLayer).xyz;
    vec3 destNormalRaw = layerNormal(pixel, sampleIndex, transparentLayer).xyz;
    float destLen2 = dot(destNormalRaw, destNormalRaw);

    if (destLen2 < 0.00000001)
        return vec3(0.0);

    vec3 destNormal = destNormalRaw * inversesqrt(destLen2);

    int stride = shadowStride();
    ivec2 selfLight = lightTexelForScreen(pixel);

    // This screen pixel is the one the lighting pass traced.
    if (screenPixelForLight(selfLight) == pixel)
    {
        vec4 self = combinedLight(
            selfLight,
            sampleIndex,
            destPos,
            destNormal,
            transparentLayer
        );
        int selfTraced = tracedSample(self);

        if (selfTraced == sampleIndex)
            return self.rgb;

        if (selfTraced >= 0 &&
            sameSurface(pixel, selfTraced, destPos, destNormal, transparentLayer))
            return self.rgb;
    }

    vec3 sum = vec3(0.0);
    float weightSum = 0.0;
    vec3 bestRgb = vec3(0.0);
    float bestDot = 0.2;

    if (stride <= 1)
    {
        // Every pixel was traced. A sample that is a different surface
        // looks one pixel around for a traced sample of its own surface.
        for (int dy = -1; dy <= 1; ++dy)
        {
            for (int dx = -1; dx <= 1; ++dx)
            {
                accumulateTap(
                    pixel + ivec2(dx, dy),
                    sampleIndex,
                    destPos,
                    destNormal,
                    transparentLayer,
                    1.0,
                    sum,
                    weightSum,
                    bestRgb,
                    bestDot
                );
            }
        }
    }
    else
    {
        // Four corners of the stride cell, as lighting texels.
        // The bilinear factor only matters when more than one corner
        // is the same surface; the weights are normalized below.
        ivec2 gSize = gbufferSize();
        ivec2 maxLattice = ((gSize - ivec2(1)) / stride) * stride;
        ivec2 base = min((pixel / stride) * stride, maxLattice);
        ivec2 next = min(base + ivec2(stride), maxLattice);
        vec2 span = vec2(max(next - base, ivec2(1)));
        vec2 f = clamp(vec2(pixel - base) / span, vec2(0.0), vec2(1.0));

        ivec2 baseLight = base / stride;
        ivec2 nextLight = next / stride;

        ivec2 taps[4] = ivec2[](
            baseLight,
            ivec2(nextLight.x, baseLight.y),
            ivec2(baseLight.x, nextLight.y),
            nextLight
        );

        float bilinear[4] = float[](
            (1.0 - f.x) * (1.0 - f.y),
            f.x * (1.0 - f.y),
            (1.0 - f.x) * f.y,
            f.x * f.y
        );

        for (int i = 0; i < 4; ++i)
        {
            accumulateTap(
                taps[i],
                sampleIndex,
                destPos,
                destNormal,
                transparentLayer,
                bilinear[i],
                sum,
                weightSum,
                bestRgb,
                bestDot
            );
        }
    }

    if (weightSum > 0.0001)
        return sum / weightSum;

    return bestRgb;
}

void main()
{
    ivec2 pixel = ivec2(gl_FragCoord.xy);
    vec3 accum = vec3(0.0);

    for (uint s = 0u; s < GEOMETRY_SAMPLES; ++s)
    {
        int sampleIndex = int(s);
        vec4 opaquePosition = fetchGPosition(pixel, sampleIndex);
        vec4 transparentPosition = fetchTGPosition(pixel, sampleIndex);
        bool opaqueHit = opaquePosition.a > 0.0;
        bool transparentHit = transparentPosition.a > 0.0;

        if (!opaqueHit && !transparentHit)
            continue;

        // -------------------------------------------------
        // Opaque GBuffer
        // -------------------------------------------------
        vec3 opaqueColor = vec3(0.0);

        if (opaqueHit)
        {
            opaqueColor =
                fetchGAlbedo(pixel, sampleIndex).rgb *
                gatherLight(pixel, sampleIndex, false);
        }

        // -------------------------------------------------
        // Transparent GBuffer
        // -------------------------------------------------
        vec3 transparentColor = vec3(0.0);
        float transparentAlpha = 0.0;

        if (transparentHit)
        {
            vec4 albedo = fetchTGAlbedo(pixel, sampleIndex);
            transparentColor =
                albedo.rgb *
                gatherLight(pixel, sampleIndex, true);
            transparentAlpha = albedo.a;
        }

        // -------------------------------------------------
        // Mix this sample, then resolve below
        // -------------------------------------------------
        accum += mix(opaqueColor, transparentColor, transparentAlpha);
    }

    // Empty samples stay black. Dividing by the full count is the resolve.
    vec3 hdrColor = accum / float(GEOMETRY_SAMPLES);
    const float exposure = 1.0;
    hdrColor *= exposure;

    vec3 mapped = hdrColor / (hdrColor + vec3(1.0));
    outColor = vec4(mapped, 1.0);
}
