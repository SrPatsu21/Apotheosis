#pragma once

#include "AccelerationStructureGPU.hpp"

#include "vulkan_core/BufferManager.hpp"

#include <stdexcept>

/**
 * The TLAS buffers of one frame in flight.
 * nodes and instances are what the shader reads.
 * The staging pair is host visible and copied into them on the GPU.
 */
struct TlasGpuGroup
{
    AccelerationStructureGPU nodes;
    AccelerationStructureGPU instances;
    AccelerationStructureGPU nodeStaging;
    AccelerationStructureGPU instanceStaging;

    VkDeviceSize nodeBytes = 0;
    VkDeviceSize instanceBytes = 0;

    bool ready() const
    {
        return instanceStaging.mapped != nullptr;
    }

    void create(
        BufferManager* bufferManager,
        VkDeviceSize nodeSize,
        VkDeviceSize instanceSize
    )
    {
        createDevice(bufferManager, nodes, nodeSize);
        createDevice(bufferManager, instances, instanceSize);
        createStaging(bufferManager, nodeStaging, nodeSize);
        createStaging(bufferManager, instanceStaging, instanceSize);
    }

    void destroy(VkDevice device)
    {
        nodes.destroy(device);
        instances.destroy(device);
        nodeStaging.destroy(device);
        instanceStaging.destroy(device);
        nodeBytes = 0;
        instanceBytes = 0;
    }

private:

    static void createDevice(
        BufferManager* bufferManager,
        AccelerationStructureGPU& out,
        VkDeviceSize size
    )
    {
        bufferManager->createBuffer(
            size,
            VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
            out.buffer
        );

        bufferManager->allocateBufferMemory(
            out.buffer,
            VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
            out.memory
        );

        if (vkBindBufferMemory(bufferManager->getDevice(), out.buffer, out.memory, 0) != VK_SUCCESS)
            throw std::runtime_error("TlasGpuGroup: failed to bind TLAS buffer memory");
    }

    static void createStaging(
        BufferManager* bufferManager,
        AccelerationStructureGPU& out,
        VkDeviceSize size
    )
    {
        bufferManager->createBuffer(
            size,
            VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
            out.buffer
        );

        bufferManager->allocateBufferMemory(
            out.buffer,
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
            out.memory
        );

        const VkDevice device = bufferManager->getDevice();

        if (vkBindBufferMemory(device, out.buffer, out.memory, 0) != VK_SUCCESS)
            throw std::runtime_error("TlasGpuGroup: failed to bind TLAS staging memory");

        if (vkMapMemory(device, out.memory, 0, size, 0, &out.mapped) != VK_SUCCESS)
            throw std::runtime_error("TlasGpuGroup: failed to map TLAS staging memory");
    }
};
