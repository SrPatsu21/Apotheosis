#pragma once

#include <vulkan/vulkan.h>

// One lighting texel per stride-by-stride block of the screen.
// The lighting pass renders this extent, so it launches that many threads.
inline VkExtent2D lightingImageExtent(VkExtent2D screen, uint32_t stride)
{
    if (stride < 1u)
        stride = 1u;

    VkExtent2D light{};
    light.width = screen.width == 0u
        ? 1u
        : (screen.width + stride - 1u) / stride;
    light.height = screen.height == 0u
        ? 1u
        : (screen.height + stride - 1u) / stride;
    return light;
}

class DeferredLightingBuffer
{
private:

    struct Target
    {
        VkImage image = VK_NULL_HANDLE;
        VkDeviceMemory memory = VK_NULL_HANDLE;
        VkImageView view = VK_NULL_HANDLE;
    };

    // Light that reached the surface. Albedo stays in the GBuffer.
    // Opaque and transparent are separate: one light cannot cover both.
    Target opaque;
    Target transparent;

    VkSampler sampler = VK_NULL_HANDLE;

    VkExtent2D extent{};
    VkSampleCountFlagBits samples = VK_SAMPLE_COUNT_1_BIT;

public:

    void create(
        VkDevice device,
        VkPhysicalDevice physicalDevice,
        VkExtent2D extent,
        VkSampleCountFlagBits samples
    );

    void destroy(VkDevice device);

    VkImage getImage() const { return opaque.image; };
    VkImageView getView() const { return opaque.view; };
    VkImageView getTransparentView() const { return transparent.view; };
    VkSampler getSample() const { return sampler; };

    VkExtent2D getExtent() const { return extent; };
    VkSampleCountFlagBits getSamples() const { return samples; };

private:

    void createTarget(
        VkDevice device,
        VkPhysicalDevice physicalDevice,
        VkSampleCountFlagBits samples,
        Target& target
    );

    void destroyTarget(VkDevice device, Target& target);
};
