#pragma once

#include <stdexcept>
#include <string>

#include "vulkan_core/CoreVulkan.hpp"

/**
 * Entry points of VK_KHR_acceleration_structure. Extension commands are not
 * guaranteed to be exported by the Vulkan loader, so they are fetched from the
 * device once it was created with the extension enabled.
 */
struct RayTracingFunctions
{
    PFN_vkCreateAccelerationStructureKHR createAccelerationStructure = nullptr;
    PFN_vkDestroyAccelerationStructureKHR destroyAccelerationStructure = nullptr;
    PFN_vkGetAccelerationStructureBuildSizesKHR getBuildSizes = nullptr;
    PFN_vkGetAccelerationStructureDeviceAddressKHR getDeviceAddress = nullptr;
    PFN_vkCmdBuildAccelerationStructuresKHR cmdBuild = nullptr;

    void load(VkDevice device)
    {
        createAccelerationStructure = fetch<PFN_vkCreateAccelerationStructureKHR>(device, "vkCreateAccelerationStructureKHR");
        destroyAccelerationStructure = fetch<PFN_vkDestroyAccelerationStructureKHR>(device, "vkDestroyAccelerationStructureKHR");
        getBuildSizes = fetch<PFN_vkGetAccelerationStructureBuildSizesKHR>(device, "vkGetAccelerationStructureBuildSizesKHR");
        getDeviceAddress = fetch<PFN_vkGetAccelerationStructureDeviceAddressKHR>(device, "vkGetAccelerationStructureDeviceAddressKHR");
        cmdBuild = fetch<PFN_vkCmdBuildAccelerationStructuresKHR>(device, "vkCmdBuildAccelerationStructuresKHR");
    }

private:

    template<typename Function>
    static Function fetch(VkDevice device, const char* name)
    {
        Function function = reinterpret_cast<Function>(vkGetDeviceProcAddr(device, name));

        if (!function)
            throw std::runtime_error(std::string("missing device function: ") + name);

        return function;
    }
};