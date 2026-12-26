#pragma once

#include "vulkan_core/CoreVulkan.hpp"
#include <vector>

class CameraBufferManager;
class IAccelerationBackend;

class GlobalDescriptorManager
{
private:
    VkDevice device; ///< Vulkan logical device (non-owning)

    VkDescriptorSetLayout descriptorSetLayout{VK_NULL_HANDLE}; ///< Global descriptor set layout
    VkDescriptorPool descriptorPool{VK_NULL_HANDLE}; ///< Descriptor pool for global sets
    std::vector<VkDescriptorSet> descriptorSets; ///< One descriptor set per frame-in-flight

public:

    /**
     * Set 0: binding 0 is the camera; the ray tracing bindings (1 and up) come
     * from the acceleration backend.
     */
    GlobalDescriptorManager(
        VkDevice device,
        CameraBufferManager* cameraBufferManager,
        IAccelerationBackend* accelerationBackend,
        uint32_t maxFramesInFlight
    );

    ~GlobalDescriptorManager();

    VkDescriptorSetLayout getLayout() const { return descriptorSetLayout; }
    VkDescriptorPool getDescriptorPool() const { return descriptorPool; }
    std::vector<VkDescriptorSet> getDescriptorSets() const { return descriptorSets; }
};
