#pragma once

#include "vulkan_core/CoreVulkan.hpp"
#include "../../vulkan_core/render_pass/RenderPassManager.hpp"

class TransparentGBufferRenderPassProvider
{
public:

    static void build(
        RenderPassManager::Description& description,
        VkSampleCountFlagBits msaaSamples,
        VkFormat depthFormat
    );
};