#pragma once

#include "vulkan_core/CoreVulkan.hpp"
#include "../../render/GraphicsPipelineManager.hpp"
#include "../../render/GlobalDescriptorManager.hpp"
#include "../../scene/particle/ParticleData.hpp"
#include "../../scene/particle/ParticleInstanceDescriptorManager.hpp"

// TODO improve

class ParticleRecord
{
public:

    static void record(
        VkCommandBuffer cmd,
        uint32_t currentFrame,
        GraphicsPipelineManager* graphicsPipeline,
        VkDescriptorSet globalSet,
        ParticleInstanceDescriptorManager* particleInstanceDescriptorManager,
        const std::vector<ParticleData>& particles
    );
};