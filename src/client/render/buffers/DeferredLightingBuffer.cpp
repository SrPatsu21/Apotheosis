#include "DeferredLightingBuffer.hpp"
#include "../../vulkan_core/image/VulkanImageUtils.hpp"

#include <stdexcept>

void DeferredLightingBuffer::createTarget(
    VkDevice device,
    VkPhysicalDevice physicalDevice,
    VkSampleCountFlagBits sampleCount,
    Target& target
)
{
    createImage(
        physicalDevice,
        device,
        extent.width,
        extent.height,
        1,
        sampleCount,
        VK_FORMAT_R16G16B16A16_SFLOAT,
        VK_IMAGE_TILING_OPTIMAL,
        VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
        VK_IMAGE_USAGE_SAMPLED_BIT,
        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
        target.image,
        target.memory
    );

    target.view = createImageView(
        device,
        target.image,
        VK_FORMAT_R16G16B16A16_SFLOAT,
        VK_IMAGE_ASPECT_COLOR_BIT,
        1
    );
}

void DeferredLightingBuffer::create(
    VkDevice device,
    VkPhysicalDevice physicalDevice,
    VkExtent2D extent,
    VkSampleCountFlagBits samples
)
{
    this->extent = extent;
    this->samples = samples;

    createTarget(device, physicalDevice, samples, opaque);
    createTarget(device, physicalDevice, samples, transparent);

    VkSamplerCreateInfo samplerInfo{};
    samplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;

    samplerInfo.magFilter = VK_FILTER_NEAREST;
    samplerInfo.minFilter = VK_FILTER_NEAREST;

    samplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    samplerInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;

    samplerInfo.mipLodBias = 0.0f;
    samplerInfo.anisotropyEnable = VK_FALSE;
    samplerInfo.maxAnisotropy = 1.0f;

    samplerInfo.compareEnable = VK_FALSE;
    samplerInfo.compareOp = VK_COMPARE_OP_ALWAYS;

    samplerInfo.minLod = 0.0f;
    samplerInfo.maxLod = 0.0f;

    samplerInfo.borderColor = VK_BORDER_COLOR_FLOAT_OPAQUE_BLACK;
    samplerInfo.unnormalizedCoordinates = VK_FALSE;

    if (vkCreateSampler(
        device,
        &samplerInfo,
        nullptr,
        &sampler
    ) != VK_SUCCESS)
    {
        throw std::runtime_error(
            "Failed to create DeferredLightingBuffer sampler"
        );
    }
}

void DeferredLightingBuffer::destroyTarget(
    VkDevice device,
    Target& target
)
{
    if (target.view != VK_NULL_HANDLE)
    {
        vkDestroyImageView(device, target.view, nullptr);
        target.view = VK_NULL_HANDLE;
    }

    if (target.image != VK_NULL_HANDLE)
    {
        vkDestroyImage(device, target.image, nullptr);
        target.image = VK_NULL_HANDLE;
    }

    if (target.memory != VK_NULL_HANDLE)
    {
        vkFreeMemory(device, target.memory, nullptr);
        target.memory = VK_NULL_HANDLE;
    }
}

void DeferredLightingBuffer::destroy(VkDevice device)
{
    if (sampler != VK_NULL_HANDLE)
    {
        vkDestroySampler(device, sampler, nullptr);
        sampler = VK_NULL_HANDLE;
    }

    destroyTarget(device, opaque);
    destroyTarget(device, transparent);
}
