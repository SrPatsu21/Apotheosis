#pragma once

#include <memory>

#include "IAccelerationBackend.hpp"
#include "../ConfigTable.hpp"

class BufferManager;

/**
 * Creates the acceleration backend that ConfigTable::rayTracing asks for.
 * Called once, by the ResourceManager.
 */
class AccelerationBackendFactory
{
public:

    static std::unique_ptr<IAccelerationBackend> create(
        const Config::ConfigTable& config,
        VkPhysicalDevice physicalDevice,
        BufferManager* bufferManager
    );
};