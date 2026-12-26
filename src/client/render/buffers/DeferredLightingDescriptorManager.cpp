#include "DeferredLightingDescriptorManager.hpp"

#include <array>
#include <stdexcept>

DeferredLightingDescriptorManager::
DeferredLightingDescriptorManager(
    VkDevice device,
    DeferredLightingBuffer* deferredLightingBuffer
)
    : device(device)
{
    #ifndef NDEBUG
    if (deferredLightingBuffer == nullptr)
        throw std::runtime_error("DeferredLightingDescriptorManager: Lighting is null");
    #endif

    // ------------------------------------------------------------
    // Descriptor Set Layout
    //
    // set = 0
    //
    // binding 0 -> opaque light that reached the surface
    // binding 1 -> transparent light that reached the surface
    // ------------------------------------------------------------

    std::array<VkDescriptorSetLayoutBinding, 2> bindings{};

    for (uint32_t i = 0; i < bindings.size(); ++i)
    {
        bindings[i].binding = i;
        bindings[i].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        bindings[i].descriptorCount = 1;
        bindings[i].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
        bindings[i].pImmutableSamplers = nullptr;
    }

    VkDescriptorSetLayoutCreateInfo layoutInfo{};
    layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    layoutInfo.bindingCount = static_cast<uint32_t>(bindings.size());
    layoutInfo.pBindings = bindings.data();

    if (vkCreateDescriptorSetLayout(
            device,
            &layoutInfo,
            nullptr,
            &descriptorSetLayout
        ) != VK_SUCCESS)
    {
        throw std::runtime_error("Failed to create DeferredLighting descriptor set layout");
    }

    // ------------------------------------------------------------
    // Descriptor Pool
    // ------------------------------------------------------------

    VkDescriptorPoolSize poolSize{};
    poolSize.type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    poolSize.descriptorCount = 2;

    VkDescriptorPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    poolInfo.poolSizeCount = 1;
    poolInfo.pPoolSizes = &poolSize;
    poolInfo.maxSets = 1;

    if (vkCreateDescriptorPool(
            device,
            &poolInfo,
            nullptr,
            &descriptorPool
        ) != VK_SUCCESS)
    {
        throw std::runtime_error(
            "Failed to create DeferredLighting descriptor pool"
        );
    }

    // ------------------------------------------------------------
    // Allocate Descriptor Set
    // ------------------------------------------------------------

    VkDescriptorSetAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocInfo.descriptorPool = descriptorPool;
    allocInfo.descriptorSetCount = 1;
    allocInfo.pSetLayouts = &descriptorSetLayout;

    if (vkAllocateDescriptorSets(
            device,
            &allocInfo,
            &descriptorSet
        ) != VK_SUCCESS)
    {
        throw std::runtime_error("Failed to allocate DeferredLighting descriptor set");
    }

    // ------------------------------------------------------------
    // Image Info
    // ------------------------------------------------------------

    std::array<VkDescriptorImageInfo, 2> imageInfos{};
    const std::array<VkImageView, 2> views = {
        deferredLightingBuffer->getView(),
        deferredLightingBuffer->getTransparentView()
    };

    for (size_t i = 0; i < imageInfos.size(); ++i)
    {
        imageInfos[i].sampler = deferredLightingBuffer->getSample();
        imageInfos[i].imageView = views[i];
        imageInfos[i].imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    }

    // ------------------------------------------------------------
    // Descriptor Write
    // ------------------------------------------------------------

    std::array<VkWriteDescriptorSet, 2> writes{};

    for (uint32_t i = 0; i < writes.size(); ++i)
    {
        writes[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        writes[i].dstSet = descriptorSet;
        writes[i].dstBinding = i;
        writes[i].dstArrayElement = 0;
        writes[i].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        writes[i].descriptorCount = 1;
        writes[i].pImageInfo = &imageInfos[i];
    }

    vkUpdateDescriptorSets(
        device,
        static_cast<uint32_t>(writes.size()),
        writes.data(),
        0,
        nullptr
    );
}

DeferredLightingDescriptorManager::
~DeferredLightingDescriptorManager()
{
    if (descriptorPool != VK_NULL_HANDLE)
    {
        vkDestroyDescriptorPool(device, descriptorPool, nullptr);
        descriptorPool = VK_NULL_HANDLE;
    }

    if (descriptorSetLayout != VK_NULL_HANDLE)
    {
        vkDestroyDescriptorSetLayout(device, descriptorSetLayout, nullptr);
        descriptorSetLayout = VK_NULL_HANDLE;
    }
}