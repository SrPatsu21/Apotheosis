#pragma once

#include <array>
#include <cstddef>

#include "vulkan_core/CoreVulkan.hpp"
#include "common/geometry/Vertex.hpp"

/**
 * Vulkan vertex-input description of Vertex (binding 0, per-vertex rate).
 */
namespace VertexLayout
{
    inline VkVertexInputBindingDescription getBindingDescription()
    {
        return VkVertexInputBindingDescription{
            0, sizeof(Vertex), VK_VERTEX_INPUT_RATE_VERTEX
        };
    }

    inline const std::array<VkVertexInputAttributeDescription, 4>& getAttributeDescriptions()
    {
        static const std::array<VkVertexInputAttributeDescription, 4> attributes{{
            {0, 0, VK_FORMAT_R32G32B32_SFLOAT,    offsetof(Vertex, pos)},
            {1, 0, VK_FORMAT_R32G32B32_SFLOAT,    offsetof(Vertex, normal)},
            {2, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(Vertex, tangent)},
            {3, 0, VK_FORMAT_R32G32_SFLOAT,       offsetof(Vertex, texCoord)}
        }};

        return attributes;
    }
}