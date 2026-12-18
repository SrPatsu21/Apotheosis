#include "RayTracingSelector.hpp"

#include <iostream>

#include "vulkan_core/CoreVulkan.hpp"

namespace
{
    // TODO: remove when HardwareRtBackend exists (5g.4).
    constexpr bool HARDWARE_BACKEND_IMPLEMENTED = false;
}

Config::RayTracingBackend RayTracingSelector::select(
    const Config::ConfigTable& config,
    const CoreVulkan& coreVulkan
)
{
    Config::RayTracingBackend backend = Config::RayTracingBackend::ShaderBVH;

    const bool wantsRayTracing = config.lighting.has(Config::LightingBits::RayTracing);

    if (
        wantsRayTracing &&
        HARDWARE_BACKEND_IMPLEMENTED &&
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