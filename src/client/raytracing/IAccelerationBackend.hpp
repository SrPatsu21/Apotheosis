#pragma once

#include <cstdint>
#include <vector>

#include <glm/glm.hpp>

#include "vulkan_core/CoreVulkan.hpp"

#include "common/assets/AssetIdentity.hpp"
#include "common/geometry/SubMesh.hpp"
#include "common/geometry/Vertex.hpp"

/// Identifies one BLAS inside a backend. Only meaningful for the backend that
/// returned it.
using BLASHandle = uint32_t;

constexpr BLASHandle INVALID_BLAS = 0xFFFFFFFFu;

/**
 * One placed BLAS, as the scene reports it. Backend-neutral on purpose: each
 * backend derives what it needs (the shader BVH wants the inverse and the
 * world bounds, the hardware path wants the 3x4 matrix).
 */
struct AccelerationInstance
{
    glm::mat4 transform; // object space -> world space
    BLASHandle blas;
    uint32_t submeshIndex;
};

/// A binding a backend adds to the global descriptor set (set 0). Binding 0 is
/// the camera and belongs to the GlobalDescriptorManager.
struct AccelerationDescriptorBinding
{
    uint32_t binding;
    VkDescriptorType type;
    VkShaderStageFlags stages;
};

/**
 * How rays are traced against the scene: the shader BVH (built on the CPU,
 * traversed in the shader) or the native acceleration structures.
 *
 * Implementations are chosen by AccelerationStructureManager from the
 * ConfigTable.
 */
class IAccelerationBackend
{
public:

    virtual ~IAccelerationBackend() = default;

    /// Creates the BLAS of every submesh of a mesh that has triangles (and
    /// skips the ones that already exist). The addresses are those of the
    /// mesh's vertex and index buffers.
    virtual void createBLASes(
        AssetHandle asset,
        uint64_t vertexAddress,
        uint64_t indexAddress,
        const std::vector<Vertex>& vertices,
        const std::vector<uint32_t>& indices,
        const std::vector<SubMesh>& subMeshes
    ) = 0;

    /// INVALID_BLAS for a submesh without triangles.
    virtual BLASHandle getBLAS(
        const SubMeshKey& key
    ) const = 0;

    /// Drops every BLAS and resets build offsets and counters. Capacity
    /// buffers stay allocated. The caller waits until the GPU is finished
    /// with them.
    virtual void clear() = 0;

    /// Rebuilds the TLAS for this frame in flight.
    virtual void updateTLAS(
        uint32_t frame,
        const std::vector<AccelerationInstance>& instances
    ) = 0;

    /// Records, into the command buffer of the frame and outside any render
    /// pass, the work the backend needs on the GPU before the shaders run (the
    /// hardware backend builds the TLAS here; the shader BVH has nothing to do).
    virtual void recordBuild(
        VkCommandBuffer cmd,
        uint32_t frame
    ) = 0;

    // Descriptors (global set)

    virtual std::vector<AccelerationDescriptorBinding> getDescriptorBindings() const = 0;

    virtual std::vector<VkDescriptorPoolSize> getDescriptorPoolSizes(
        uint32_t setCount
    ) const = 0;

    /// Writes this backend's bindings into the descriptor set of a frame.
    virtual void writeDescriptorSet(
        VkDevice device,
        VkDescriptorSet set,
        uint32_t frame
    ) = 0;
};