#pragma once

#include "vulkan_core/CoreVulkan.hpp"
#include "../../render/GraphicsPipelineManager.hpp"

class LightingRecord
{
public:

    static void record(
        VkCommandBuffer cmd,
        GraphicsPipelineManager* graphicsPipeline,
        VkDescriptorSet globalSet,
        VkDescriptorSet gBufferSet,
        VkDescriptorSet lightSet,
        VkDescriptorSet transparentGBufferSet,
        VkDescriptorSet materialSet,
        const Config::ConfigTable& config
    );
};