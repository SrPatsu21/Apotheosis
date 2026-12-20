#pragma once

#include "vulkan_core/CoreVulkan.hpp"
#include "vulkan_core/BufferManager.hpp"

#include <cstring>

class IndexBufferManager
{
private:
    VkDevice device;

    VkBuffer indexBuffer;
    VkDeviceMemory indexBufferMemory;
public:
    IndexBufferManager(
        VkDevice device,
        BufferManager* bufferManager,
        const std::vector<uint32_t>& indices,
        VkBufferUsageFlags extraUsage = 0
    );

    IndexBufferManager(const IndexBufferManager&) = delete;
    IndexBufferManager& operator=(const IndexBufferManager&) = delete;

    IndexBufferManager(IndexBufferManager&&) noexcept = delete;
    IndexBufferManager& operator=(IndexBufferManager&&) noexcept = delete;

    ~IndexBufferManager();

    VkBuffer getIndexBuffer() const {return indexBuffer;}
    VkDeviceMemory getIndexBufferMemory() const {return indexBufferMemory;}
};