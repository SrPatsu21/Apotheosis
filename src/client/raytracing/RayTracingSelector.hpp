#pragma once

#include "../ConfigTable.hpp"

class CoreVulkan;

/**
 * Decides which ray tracing backend to use, from what the driver supports and
 * what the configuration asks for. Called once, after the device exists and
 * before anything that depends on the backend is created.
 */
class RayTracingSelector
{
public:

    static Config::RayTracingBackend select(
        const Config::ConfigTable& config,
        const CoreVulkan& coreVulkan
    );
};