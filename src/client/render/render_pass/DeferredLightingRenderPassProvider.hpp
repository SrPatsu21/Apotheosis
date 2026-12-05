#pragma once

#include "vulkan_core/CoreVulkan.hpp"
#include "../../vulkan_core/render_pass/RenderPassManager.hpp"

class DeferredLightingRenderPassProvider
{
public:
    static void build(
        RenderPassManager::Description& description,
        VkSampleCountFlagBits msaaSamples
    );
};