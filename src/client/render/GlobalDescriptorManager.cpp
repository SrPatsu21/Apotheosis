#include "GlobalDescriptorManager.hpp"

#include "../scene/camera/CameraBufferManager.hpp"
#include "../scene/camera/UniformBufferGlobal.hpp"
#include "../raytracing/IAccelerationBackend.hpp"

#include <stdexcept>

GlobalDescriptorManager::GlobalDescriptorManager(
    VkDevice device,
    CameraBufferManager* cameraBufferManager,
    IAccelerationBackend* accelerationBackend,
    uint32_t maxFramesInFlight
)
    : device(device)
{
    #ifndef NDEBUG
    if (!accelerationBackend)
    {
        throw std::runtime_error(
            "GlobalDescriptorManager: invalid acceleration backend"
        );
    }
    #endif

    // ============================================================
    // Layout (set 0)
    // ============================================================

    std::vector<VkDescriptorSetLayoutBinding> bindings;
    bindings.reserve(accelerationBackend->getDescriptorBindings().size() + 1);

    // binding 0 - Global camera UBO
    VkDescriptorSetLayoutBinding cameraBinding{};
    cameraBinding.binding = 0;
    cameraBinding.descriptorCount = 1;
    cameraBinding.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    cameraBinding.stageFlags =
        VK_SHADER_STAGE_VERTEX_BIT |
        VK_SHADER_STAGE_FRAGMENT_BIT;

    bindings.push_back(cameraBinding);

    // bindings 1 and up - ray tracing, as the backend defines them
    for (
        const AccelerationDescriptorBinding& accelerationBinding :
        accelerationBackend->getDescriptorBindings()
    ) {
        VkDescriptorSetLayoutBinding binding{};
        binding.binding = accelerationBinding.binding;
        binding.descriptorCount = 1;
        binding.descriptorType = accelerationBinding.type;
        binding.stageFlags = accelerationBinding.stages;

        bindings.push_back(binding);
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
        throw std::runtime_error(
            "Failed to create global descriptor set layout"
        );
    }

    // ============================================================
    // Pool
    // ============================================================

    std::vector<VkDescriptorPoolSize> poolSizes;

    // UBO, one per frame in flight
    poolSizes.push_back({ VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, maxFramesInFlight });

    for (const VkDescriptorPoolSize& size : accelerationBackend->getDescriptorPoolSizes(maxFramesInFlight))
        poolSizes.push_back(size);

    VkDescriptorPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    poolInfo.poolSizeCount = static_cast<uint32_t>(poolSizes.size());
    poolInfo.pPoolSizes = poolSizes.data();
    poolInfo.maxSets = maxFramesInFlight;

    if (vkCreateDescriptorPool(
            device,
            &poolInfo,
            nullptr,
            &descriptorPool
        ) != VK_SUCCESS)
    {
        throw std::runtime_error(
            "Failed to create global descriptor pool"
        );
    }

    // ============================================================
    // Allocate
    // ============================================================

    std::vector<VkDescriptorSetLayout> layouts(
        maxFramesInFlight,
        descriptorSetLayout
    );

    VkDescriptorSetAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocInfo.descriptorPool = descriptorPool;
    allocInfo.descriptorSetCount = maxFramesInFlight;
    allocInfo.pSetLayouts = layouts.data();

    descriptorSets.resize(
        maxFramesInFlight
    );

    if (vkAllocateDescriptorSets(
            device,
            &allocInfo,
            descriptorSets.data()
        ) != VK_SUCCESS)
    {
        throw std::runtime_error(
            "Failed to allocate global descriptor sets"
        );
    }

    // ============================================================
    // Populate
    // ============================================================

    auto buffers = cameraBufferManager->getUniformBuffers();

    for (uint32_t i = 0; i < maxFramesInFlight; i++)
    {
        VkDescriptorBufferInfo cameraInfo{};

        cameraInfo.buffer = buffers[i];
        cameraInfo.offset = 0;
        cameraInfo.range = sizeof(UniformBufferGlobal);

        VkWriteDescriptorSet cameraWrite{};
        cameraWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        cameraWrite.dstSet = descriptorSets[i];
        cameraWrite.dstBinding = 0;
        cameraWrite.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        cameraWrite.descriptorCount = 1;
        cameraWrite.pBufferInfo = &cameraInfo;

        vkUpdateDescriptorSets(
            device,
            1,
            &cameraWrite,
            0,
            nullptr
        );

        // The backend writes its own bindings (BVH buffers or the TLAS).
        accelerationBackend->writeDescriptorSet(
            device,
            descriptorSets[i],
            i
        );
    }
}

GlobalDescriptorManager::~GlobalDescriptorManager()
{
    if (descriptorPool)
    {
        vkDestroyDescriptorPool(device, descriptorPool, nullptr);
    }
    if (descriptorSetLayout)
    {
        vkDestroyDescriptorSetLayout(device, descriptorSetLayout, nullptr);
    }
}