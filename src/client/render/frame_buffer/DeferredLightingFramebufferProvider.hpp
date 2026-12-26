#pragma once

#include "vulkan_core/CoreVulkan.hpp"

class DeferredLightingFramebufferProvider
{
public:

    static void build(
        VkImageView opaqueView,
        VkImageView transparentView,
        std::size_t framebufferCount,
        std::vector<std::vector<VkImageView>>& attachmentsVector
    );
};
