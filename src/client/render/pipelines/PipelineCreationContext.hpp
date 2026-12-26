#pragma once

#include "vulkan_core/CoreVulkan.hpp"

struct PipelineCreationContext
{
    VkDevice device;
    VkRenderPass gBufferRenderPass;
    VkRenderPass lightRenderPass;
    VkRenderPass compositeRenderPass;

    VkDescriptorSetLayout globalLayout;
    VkDescriptorSetLayout materialLayout;
    VkDescriptorSetLayout particleLayout;
    VkDescriptorSetLayout instanceLayout;

    VkDescriptorSetLayout gBufferLayout;
    VkDescriptorSetLayout transparentGBufferLayout;
    VkDescriptorSetLayout lightingLayout;
    VkDescriptorSetLayout deferredLightingLayout;

    VkSampleCountFlagBits msaa;

    // Sample count of the geometry and transparent GBuffer passes.
    // Composite and particles stay on msaa (one sample).
    VkSampleCountFlagBits geometrySamples = VK_SAMPLE_COUNT_1_BIT;

    // Sample count of the lighting pass. Independent of geometrySamples.
    VkSampleCountFlagBits lightSamples = VK_SAMPLE_COUNT_1_BIT;

    VkPhysicalDeviceVulkan12Features supportedFeatures12;

    const Config::ConfigTable* config;
};
