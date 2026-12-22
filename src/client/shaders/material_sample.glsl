// Samples a material texture as 2D, cube, or cube array.
// The top two bits of the handle select the kind. Declared before this file:
//   sampler2D textures[]
//   samplerCube cubeTextures[]
//   samplerCubeArray cubeArrayTextures[]

uint textureKind(uint handle)
{
    return handle >> 30u;
}

uint textureIndexOf(uint handle)
{
    return handle & 0x3fffffffu;
}

vec4 sampleMaterialTexture(uint handle, vec2 uv, vec3 direction)
{
    uint index = textureIndexOf(handle);
    uint kind = textureKind(handle);

    if (kind == 1u)
        return texture(cubeTextures[index], direction);

    if (kind == 2u)
        return texture(cubeArrayTextures[index], vec4(direction, 0.0));

    return texture(textures[index], uv);
}

vec4 sampleMaterialTextureLod(uint handle, vec2 uv, vec3 direction, float lod)
{
    uint index = textureIndexOf(handle);
    uint kind = textureKind(handle);

    if (kind == 1u)
        return textureLod(cubeTextures[index], direction, lod);

    if (kind == 2u)
        return textureLod(cubeArrayTextures[index], vec4(direction, 0.0), lod);

    return textureLod(textures[index], uv, lod);
}
