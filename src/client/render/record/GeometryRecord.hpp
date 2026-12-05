#pragma once

#include <vulkan/vulkan.h>
#include <cstdint>

#include "../../render/GraphicsPipelineManager.hpp"
#include "../../scene/RenderInstanceManager.hpp"
#include "../../render/RenderBatch.hpp"
#include "../../scene/instance/InstanceDescriptorManager.hpp"

class GeometryRecord
{
public:

    static void record(
        VkCommandBuffer cmd,

        GraphicsPipelineManager* graphicsPipeline,

        VkDescriptorSet globalSet,
        VkDescriptorSet materialSet,
        VkDescriptorSet instanceSet,

        RenderInstanceManager* renderInstanceManager,

        uint32_t firstBatch,
        uint32_t lastBatch,
        uint32_t& currentOffset
    );
};