#pragma once

#include "vulkan_core/CoreVulkan.hpp"
#include "../../render/GraphicsPipelineManager.hpp"

class CompositeRecord
{
public:

    static void record(
        VkCommandBuffer cmd,
        GraphicsPipelineManager* graphicsPipeline,
        VkDescriptorSet deferredLightingSet,
        VkDescriptorSet gBufferSet,
        VkDescriptorSet transparentGBufferSet
    );
};