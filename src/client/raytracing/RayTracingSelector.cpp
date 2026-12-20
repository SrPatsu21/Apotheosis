#include "RayTracingSelector.hpp"

#include <iostream>

#include "vulkan_core/CoreVulkan.hpp"

Config::RayTracingBackend RayTracingSelector::select(
    const Config::ConfigTable& config,
    const CoreVulkan& coreVulkan
)
{
    Config::RayTracingBackend backend = Config::RayTracingBackend::ShaderBVH;

    const bool wantsRayTracing = config.lighting.has(Config::LightingBits::RayTracing);

    if (
        wantsRayTracing &&
        config.rayTracing.preferHardware &&
        coreVulkan.isHardwareRayTracingEnabled()
    )
    {
        backend = Config::RayTracingBackend::Hardware;
    }

    #ifndef NDEBUG
        std::cout
            << "Hardware ray query: "
            << (coreVulkan.isHardwareRayTracingEnabled() ? "available" : "not available")
            << " | ray tracing backend: "
            << (backend == Config::RayTracingBackend::Hardware ? "Hardware" : "ShaderBVH")
            << std::endl;
    #endif

    return backend;
}