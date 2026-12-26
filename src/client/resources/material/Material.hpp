#pragma once

#include <memory>
#include <cstdint>
#include "../texture/TextureImage.hpp"

#include <vulkan/vulkan.h>
#include <glm/vec4.hpp>

struct MaterialData
{
    enum class AlphaMode : uint32_t
    {
        OPAQUE_MODE = 1,
        MASK_MODE   = 2,
        BLEND_MODE  = 4
    };

    glm::vec4 baseColorFactor{1.0f};

    float metallicFactor = 1.0f;
    float roughnessFactor = 1.0f;

    AlphaMode alphaMode = AlphaMode::OPAQUE_MODE;
    float alphaCutoff = 0.5f;

    bool doubleSided = false;

    uint32_t baseColor;
    uint32_t normal;
    uint32_t metallicRoughness;
};

struct MaterialCPU
{
    uint32_t materialOffset;

    MaterialData::AlphaMode alphaMode = MaterialData::AlphaMode::OPAQUE_MODE;

    uint32_t baseColor;
    uint32_t normal;
    uint32_t metallicRoughness;
};

// Top two bits of a texture index select the sampler in the material set.
// 0 = sampler2D, 1 = samplerCube, 2 = samplerCubeArray. The low bits are the index.
constexpr uint32_t TextureKindShift = 30u;
constexpr uint32_t TextureKindCube = 1u << TextureKindShift;
constexpr uint32_t TextureKindCubeArray = 2u << TextureKindShift;
constexpr uint32_t TextureIndexMask = (1u << TextureKindShift) - 1u;

struct MaterialGPU
{
    glm::vec4 baseColorFactor; // 16

    float metallicFactor; // 4
    float roughnessFactor; // 4

    uint32_t alphaMode; // 4
    float alphaCutoff; // 4

    uint32_t baseColorTexture; // 4
    uint32_t normalTexture; // 4
    uint32_t metallicRoughnessTexture; // 4

    uint32_t doubleSided; // 4
}; // 48