// One geometry sample from the GBuffer declared by the caller.
// GEOMETRY_MULTISAMPLE: sampler2DMS, the third texelFetch argument is the
// sample. Otherwise sampler2D, and that argument is the mip level.

#ifdef GEOMETRY_MULTISAMPLE

// ---------------------------------------------------------
// Opaque GBuffer
// ---------------------------------------------------------

vec4 fetchGPosition(ivec2 pixel, int sampleIndex)
{
    return texelFetch(gPosition, pixel, sampleIndex);
}

vec4 fetchGNormal(ivec2 pixel, int sampleIndex)
{
    return texelFetch(gNormal, pixel, sampleIndex);
}

vec4 fetchGAlbedo(ivec2 pixel, int sampleIndex)
{
    return texelFetch(gAlbedo, pixel, sampleIndex);
}

vec4 fetchGMaterial(ivec2 pixel, int sampleIndex)
{
    return texelFetch(gMaterial, pixel, sampleIndex);
}

// ---------------------------------------------------------
// Transparent GBuffer
// ---------------------------------------------------------

vec4 fetchTGPosition(ivec2 pixel, int sampleIndex)
{
    return texelFetch(tgPosition, pixel, sampleIndex);
}

vec4 fetchTGNormal(ivec2 pixel, int sampleIndex)
{
    return texelFetch(tgNormal, pixel, sampleIndex);
}

vec4 fetchTGAlbedo(ivec2 pixel, int sampleIndex)
{
    return texelFetch(tgAlbedo, pixel, sampleIndex);
}

vec4 fetchTGMaterial(ivec2 pixel, int sampleIndex)
{
    return texelFetch(tgMaterial, pixel, sampleIndex);
}

#else

// sampler2D texelFetch takes a mip level. The sample index is unused:
// a one-sample image has only sample 0, and the level stays 0.

// ---------------------------------------------------------
// Opaque GBuffer
// ---------------------------------------------------------

vec4 fetchGPosition(ivec2 pixel, int sampleIndex)
{
    return texelFetch(gPosition, pixel, sampleIndex * 0);
}

vec4 fetchGNormal(ivec2 pixel, int sampleIndex)
{
    return texelFetch(gNormal, pixel, sampleIndex * 0);
}

vec4 fetchGAlbedo(ivec2 pixel, int sampleIndex)
{
    return texelFetch(gAlbedo, pixel, sampleIndex * 0);
}

vec4 fetchGMaterial(ivec2 pixel, int sampleIndex)
{
    return texelFetch(gMaterial, pixel, sampleIndex * 0);
}

// ---------------------------------------------------------
// Transparent GBuffer
// ---------------------------------------------------------

vec4 fetchTGPosition(ivec2 pixel, int sampleIndex)
{
    return texelFetch(tgPosition, pixel, sampleIndex * 0);
}

vec4 fetchTGNormal(ivec2 pixel, int sampleIndex)
{
    return texelFetch(tgNormal, pixel, sampleIndex * 0);
}

vec4 fetchTGAlbedo(ivec2 pixel, int sampleIndex)
{
    return texelFetch(tgAlbedo, pixel, sampleIndex * 0);
}

vec4 fetchTGMaterial(ivec2 pixel, int sampleIndex)
{
    return texelFetch(tgMaterial, pixel, sampleIndex * 0);
}

#endif

#ifdef GEOMETRY_MULTISAMPLE

ivec2 gbufferSize()
{
    return textureSize(gPosition);
}

#else

ivec2 gbufferSize()
{
    return textureSize(gPosition, 0);
}

#endif
