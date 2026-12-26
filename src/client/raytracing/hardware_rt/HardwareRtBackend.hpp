#pragma once

#include <cstdint>
#include <unordered_map>
#include <vector>

#include "../IAccelerationBackend.hpp"
#include "../RayTracingFunctions.hpp"

class BufferManager;

/**
 * Ray tracing through native acceleration structures (VK_KHR_acceleration_structure)
 * queried from the shader with ray query (VK_KHR_ray_query).
 *
 * - One BLAS per submesh, built once when the mesh is loaded.
 * - One TLAS per frame in flight, rebuilt every frame on the GPU: updateTLAS
 *   writes the instances, recordBuild records the build.
 */
class HardwareRtBackend final : public IAccelerationBackend
{
public:

    // TODO make script to set it
    static constexpr uint32_t TLAS_INSTANCE_CAPACITY = 50000;

    HardwareRtBackend(
        VkPhysicalDevice physicalDevice,
        BufferManager* bufferManager
    );

    ~HardwareRtBackend() override;

    HardwareRtBackend(const HardwareRtBackend&) = delete;
    HardwareRtBackend& operator=(const HardwareRtBackend&) = delete;

    // IAccelerationBackend

    void createBLASes(
        AssetHandle asset,
        uint64_t vertexAddress,
        uint64_t indexAddress,
        const std::vector<Vertex>& vertices,
        const std::vector<uint32_t>& indices,
        const std::vector<SubMesh>& subMeshes
    ) override;

    BLASHandle getBLAS(
        const SubMeshKey& key
    ) const override;

    void clear() override;

    void updateTLAS(
        uint32_t frame,
        const std::vector<AccelerationInstance>& instances
    ) override;

    void recordBuild(
        VkCommandBuffer cmd,
        uint32_t frame
    ) override;

    std::vector<AccelerationDescriptorBinding> getDescriptorBindings() const override;

    std::vector<VkDescriptorPoolSize> getDescriptorPoolSizes(
        uint32_t setCount
    ) const override;

    void writeDescriptorSet(
        VkDevice device,
        VkDescriptorSet set,
        uint32_t frame
    ) override;

private:

    struct BLASEntry
    {
        VkAccelerationStructureKHR handle = VK_NULL_HANDLE;
        VkBuffer buffer = VK_NULL_HANDLE;
        VkDeviceMemory memory = VK_NULL_HANDLE;
        VkDeviceAddress address = 0;

        // Copied into the metadata of every instance of this BLAS.
        uint64_t vertexAddress = 0;
        uint64_t indexAddress = 0;
        uint32_t materialIndex = 0;
        uint32_t firstTriangle = 0;
    };

    // Host visible, host coherent and persistently mapped.
    struct HostBuffer
    {
        VkBuffer buffer = VK_NULL_HANDLE;
        VkDeviceMemory memory = VK_NULL_HANDLE;
        VkDeviceAddress address = 0;
        void* mapped = nullptr;
    };

    struct FrameResources
    {
        VkAccelerationStructureKHR tlas = VK_NULL_HANDLE;
        VkBuffer tlasBuffer = VK_NULL_HANDLE;
        VkDeviceMemory tlasMemory = VK_NULL_HANDLE;

        VkBuffer scratchBuffer = VK_NULL_HANDLE;
        VkDeviceMemory scratchMemory = VK_NULL_HANDLE;
        VkDeviceAddress scratchAddress = 0; // already aligned

        HostBuffer instances; // VkAccelerationStructureInstanceKHR[]
        HostBuffer metadata; // HardwareInstanceMetadata[]

        uint32_t instanceCount = 0;
    };

    VkDevice device;
    BufferManager* bufferManager;

    RayTracingFunctions functions;
    VkDeviceSize scratchAlignment = 256;

    std::vector<BLASEntry> blases;
    std::unordered_map<SubMeshKey, BLASHandle, SubMeshKeyHasher> blasMap;

    // Created on first use of each frame index (the descriptor manager touches
    // every frame when it is created).
    std::vector<FrameResources> frames;

    void ensureFrame(uint32_t frame);
    void createFrame(FrameResources& frame);
    void destroyFrame(FrameResources& frame);

    BLASEntry buildBLAS(
        uint64_t vertexAddress,
        uint64_t indexAddress,
        uint32_t vertexCount,
        const SubMesh& subMesh
    );

    HostBuffer createHostBuffer(
        VkDeviceSize size,
        VkBufferUsageFlags usage
    );

    void destroyHostBuffer(
        HostBuffer& buffer
    );

    VkDeviceAddress alignScratch(
        VkDeviceAddress address
    ) const;
};