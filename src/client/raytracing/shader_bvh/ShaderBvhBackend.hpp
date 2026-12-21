#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

#include "common/accel/AS.hpp"
#include "common/accel/nodes/BLASInstance.hpp"
#include "common/accel/nodes/TLASInstance.hpp"
#include "common/assets/AssetIdentity.hpp"
#include "common/geometry/AABBTransform.hpp"

#include "common/accel/blas/BLASInstanceBuilder.hpp"
#include "common/accel/tlas/TLASBuildInput.hpp"
#include "common/accel/tlas/TLASInstanceBuilder.hpp"

#include "../IAccelerationBackend.hpp"
#include "BLASGpuInfo.hpp"
#include "TLASInstanceGPU.hpp"
#include "AccelerationStructureGPU.hpp"
#include "TlasGpuGroup.hpp"

#include "vulkan_core/BufferManager.hpp"
#include "vulkan_core/VulkanDebugMarker.hpp"

/**
 * Ray tracing through a BVH that is built on the CPU, uploaded to storage
 * buffers and traversed by the shader. Needs nothing beyond Vulkan 1.2.
 */
template<
    typename TLBuilderType,
    typename BLBuilderType
>
class ShaderBvhBackend final : public IAccelerationBackend
{
public:

    // TODO make an algoritm to set this values
    static constexpr uint32_t BLAS_NODE_CAPACITY = 1000000;
    static constexpr uint32_t BLAS_INSTANCE_CAPACITY = 500000;
    static constexpr uint32_t TLAS_NODE_CAPACITY = 100000;
    static constexpr uint32_t TLAS_INSTANCE_CAPACITY = 50000;

    using TLNodeType = typename TLBuilderType::NodeType;
    using BLNodeType = typename BLBuilderType::NodeType;

    using BLAS = AS<BLNodeType, BLASInstance>;
    using TLAS = AS<TLNodeType, TLASInstance>;

private:

    // A BLAS and where it lives on the GPU. A BLASHandle is the position here
    // (and AS::index).
    struct BLASEntry
    {
        std::shared_ptr<BLAS> blas;
        BLASGpuInfo gpu;
    };

    BufferManager* bufferManager;

    std::vector<BLASEntry> blases;

    std::unordered_map<SubMeshKey, BLASHandle, SubMeshKeyHasher> blasMap;

    TLAS tlas;

    // BLAS is uploaded once. Each frame in flight has its own TlasGpuGroup.
    AccelerationStructureGPU* blasBuffer;
    AccelerationStructureGPU* blasInstanceBuffer;

    std::vector<TlasGpuGroup> tlasFrames;

    uint32_t uploadedBLASCount = 0;

    uint32_t blasNodeCount = 0;
    uint32_t blasInstanceCount = 0;

    void uploadBLAS();

    void uploadTLAS(
        uint32_t frame,
        const std::vector<TLASInstanceGPU>& gpuInstances
    );

    void buildTLAS(
        uint32_t frame,
        const std::vector<TLASBuildInput>& inputs
    );

    void ensureTlasFrame(uint32_t frame);

public:

    explicit ShaderBvhBackend(
        BufferManager* bufferManager
    );

    ~ShaderBvhBackend() override;

    ShaderBvhBackend(const ShaderBvhBackend&) = delete;
    ShaderBvhBackend& operator=(const ShaderBvhBackend&) = delete;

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

    // Copies this frame's staging into the device buffers, before any render pass.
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

    // get

    TLAS& getTLAS() { return tlas; }

    const TLAS& getTLAS() const { return tlas; }
};

// =========================================================
// constructor and destructor
// =========================================================

template<typename TLBuilderType, typename BLBuilderType>
ShaderBvhBackend<TLBuilderType, BLBuilderType>::ShaderBvhBackend(
    BufferManager* bufferManager
)
    : bufferManager(bufferManager)
{
    if (!bufferManager)
    {
        throw std::invalid_argument(
            "ShaderBvhBackend: bufferManager is null"
        );
    }

    blasBuffer = new AccelerationStructureGPU();
    blasInstanceBuffer = new AccelerationStructureGPU();

    VkDevice device = bufferManager->getDevice();

    // =====================================================
    // BLAS NODE BUFFER
    // =====================================================

    bufferManager->createBuffer(
        static_cast<VkDeviceSize>(BLAS_NODE_CAPACITY) * sizeof(BLNodeType),
        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
        blasBuffer->buffer
    );

    bufferManager->allocateBufferMemory(blasBuffer->buffer, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, blasBuffer->memory, true);

    if (vkBindBufferMemory(device, blasBuffer->buffer, blasBuffer->memory, 0) != VK_SUCCESS)
        throw std::runtime_error("failed to bind BLAS node buffer memory!");

    blasBuffer->address = bufferManager->getBufferDeviceAddress(blasBuffer->buffer);

    // =====================================================
    // BLAS INSTANCE BUFFER
    // =====================================================

    bufferManager->createBuffer(
        static_cast<VkDeviceSize>(BLAS_INSTANCE_CAPACITY) * sizeof(BLASInstance),
        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
        blasInstanceBuffer->buffer
    );

    bufferManager->allocateBufferMemory(blasInstanceBuffer->buffer, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, blasInstanceBuffer->memory, true);

    if (vkBindBufferMemory(device, blasInstanceBuffer->buffer, blasInstanceBuffer->memory, 0) != VK_SUCCESS)
        throw std::runtime_error("failed to bind BLAS instance buffer memory!");

    blasInstanceBuffer->address = bufferManager->getBufferDeviceAddress(blasInstanceBuffer->buffer);
}

template<typename TLBuilderType, typename BLBuilderType>
ShaderBvhBackend<TLBuilderType, BLBuilderType>::~ShaderBvhBackend()
{
    VkDevice device = bufferManager->getDevice();

    if (blasBuffer)
    {
        blasBuffer->destroy(device);
        delete blasBuffer;
        blasBuffer = nullptr;
    }

    if (blasInstanceBuffer)
    {
        blasInstanceBuffer->destroy(device);
        delete blasInstanceBuffer;
        blasInstanceBuffer = nullptr;
    }

    for (TlasGpuGroup& frame : tlasFrames)
        frame.destroy(device);
}

// =========================================================
// BLAS
// =========================================================

template<typename TLBuilderType, typename BLBuilderType>
BLASHandle ShaderBvhBackend<TLBuilderType, BLBuilderType>::getBLAS(
    const SubMeshKey& key
) const
{
    auto it = blasMap.find(key);

    if (it == blasMap.end())
        return INVALID_BLAS;

    return it->second;
}

template<typename TLBuilderType, typename BLBuilderType>
void ShaderBvhBackend<TLBuilderType, BLBuilderType>::clear()
{
    blases.clear();
    blasMap.clear();
    tlas.clear();

    uploadedBLASCount = 0;
    blasNodeCount = 0;
    blasInstanceCount = 0;
}

template<typename TLBuilderType, typename BLBuilderType>
void ShaderBvhBackend<TLBuilderType, BLBuilderType>::createBLASes(
    AssetHandle asset,
    uint64_t vertexAddress,
    uint64_t indexAddress,
    const std::vector<Vertex>& vertices,
    const std::vector<uint32_t>& indices,
    const std::vector<SubMesh>& subMeshes
)
{
    for (uint32_t i = 0; i < static_cast<uint32_t>(subMeshes.size()); ++i)
    {
        const SubMeshKey key{ asset, i };

        if (blasMap.find(key) != blasMap.end())
            continue;

        // An empty submesh has no triangles to trace, so it gets no BLAS.
        // It can still be batched and drawn (a draw with indexCount 0 is a no-op).
        if (subMeshes[i].indexCount < 3)
            continue;

        auto blas = std::make_shared<BLAS>();

        BLASInstanceBuilder<BLBuilderType>::build(
            vertices,
            indices,
            subMeshes[i],
            blas->nodes,
            blas->instances,
            blas->bounds
        );

        if (blas->nodes.empty())
        {
            throw std::runtime_error(
                "ShaderBvhBackend: BLAS of submesh " +
                std::to_string(i) + " contains no nodes"
            );
        }

        const BLASHandle handle = static_cast<BLASHandle>(blases.size());

        blas->index = handle;

        BLASEntry entry;
        entry.blas = std::move(blas);
        entry.gpu.vertexAddress = vertexAddress;
        entry.gpu.indexAddress = indexAddress;
        entry.gpu.materialIndex = subMeshes[i].materialIndex;

        blases.emplace_back(std::move(entry));
        blasMap.emplace(key, handle);
    }

    uploadBLAS();
}

// =========================================================
// TLAS
// =========================================================

template<typename TLBuilderType, typename BLBuilderType>
void ShaderBvhBackend<TLBuilderType, BLBuilderType>::updateTLAS(
    uint32_t frame,
    const std::vector<AccelerationInstance>& instances
)
{
    std::vector<TLASBuildInput> inputs;
    inputs.reserve(instances.size());

    for (const AccelerationInstance& instance : instances)
    {
        if (instance.blas >= blases.size())
            throw std::runtime_error("ShaderBvhBackend: instance refers to an invalid BLAS");

        TLASBuildInput input{};
        input.bounds = transformAABB(blases[instance.blas].blas->getBounds(), instance.transform);
        input.inverseTransform = glm::inverse(instance.transform);
        input.blasIndex = instance.blas;
        input.submeshIndex = instance.submeshIndex;

        inputs.emplace_back(input);
    }

    buildTLAS(frame, inputs);
}

template<typename TLBuilderType, typename BLBuilderType>
void ShaderBvhBackend<TLBuilderType, BLBuilderType>::buildTLAS(
    uint32_t frame,
    const std::vector<TLASBuildInput>& inputs
)
{
    tlas.clear();

    if (inputs.empty())
    {
        std::cout
            << "No instances to build TLAS"
            << std::endl;

        return;
    }

    // Shared part: the tree and the instances (what the server builds too).
    TLASInstanceBuilder<TLBuilderType>::build(
        inputs,
        tlas.nodes,
        tlas.instances
    );

    // GPU part: each instance plus what is known about its BLAS.
    std::vector<TLASInstanceGPU> gpuInstances;
    gpuInstances.reserve(tlas.instances.size());

    for (const TLASInstance& instance : tlas.instances)
    {
        const BLASGpuInfo& gpu = blases[instance.blasIndex].gpu;

        TLASInstanceGPU out{};
        out.inverseTransform = instance.inverseTransform;
        out.vertexAddress = gpu.vertexAddress;
        out.indexAddress = gpu.indexAddress;
        out.blasIndex = instance.blasIndex;
        out.nodeOffset = gpu.nodeOffset;
        out.nodeCount = gpu.nodeCount;
        out.instanceOffset = gpu.instanceOffset;
        out.materialIndex = gpu.materialIndex;
        out.submeshIndex = instance.submeshIndex;
        out.userId = INVALID_USER_ID;
        out.pad0 = 0;

        gpuInstances.emplace_back(out);
    }

    uploadTLAS(frame, gpuInstances);
}

// =========================================================
// upload
// =========================================================

template<typename TLBuilderType, typename BLBuilderType>
void ShaderBvhBackend<TLBuilderType, BLBuilderType>::uploadBLAS()
{
    if (uploadedBLASCount >= blases.size())
        return;

    uint32_t nodeOffset = blasNodeCount;

    uint32_t instanceOffset = blasInstanceCount;

    for (uint32_t i = uploadedBLASCount; i < blases.size(); ++i)
    {
        BLAS& blas = *blases[i].blas;
        BLASGpuInfo& gpu = blases[i].gpu;

        gpu.nodeOffset = nodeOffset;
        gpu.nodeCount = static_cast<uint32_t>(blas.nodes.size());

        gpu.instanceOffset = instanceOffset;
        gpu.instanceCount = static_cast<uint32_t>(blas.instances.size());

        if (
            nodeOffset + gpu.nodeCount > BLAS_NODE_CAPACITY ||
            instanceOffset + gpu.instanceCount > BLAS_INSTANCE_CAPACITY
        ) {
            throw std::runtime_error("ShaderBvhBackend: BLAS buffer capacity exceeded");
        }

        nodeOffset += gpu.nodeCount;
        instanceOffset += gpu.instanceCount;

        if (!blas.nodes.empty())
        {
            bufferManager->uploadBuffer(
                blasBuffer->buffer,
                blas.nodes.data(),
                static_cast<VkDeviceSize>(blas.nodes.size()) * sizeof(BLNodeType),
                static_cast<VkDeviceSize>(gpu.nodeOffset) * sizeof(BLNodeType)
            );
        }

        if (!blas.instances.empty())
        {
            bufferManager->uploadBuffer(
                blasInstanceBuffer->buffer,
                blas.instances.data(),
                static_cast<VkDeviceSize>(blas.instances.size()) * sizeof(BLASInstance),
                static_cast<VkDeviceSize>(gpu.instanceOffset) * sizeof(BLASInstance)
            );
        }
    }

    blasNodeCount = nodeOffset;

    blasInstanceCount = instanceOffset;

    uploadedBLASCount = static_cast<uint32_t>(blases.size());
}

template<typename TLBuilderType, typename BLBuilderType>
void ShaderBvhBackend<TLBuilderType, BLBuilderType>::ensureTlasFrame(
    uint32_t frame
)
{
    if (frame < tlasFrames.size() && tlasFrames[frame].ready())
        return;

    if (frame >= tlasFrames.size())
        tlasFrames.resize(frame + 1);

    TlasGpuGroup& slot = tlasFrames[frame];
    slot.destroy(bufferManager->getDevice());
    slot.create(
        bufferManager,
        static_cast<VkDeviceSize>(TLAS_NODE_CAPACITY) * sizeof(TLNodeType),
        static_cast<VkDeviceSize>(TLAS_INSTANCE_CAPACITY) * sizeof(TLASInstanceGPU)
    );
}

template<typename TLBuilderType, typename BLBuilderType>
void ShaderBvhBackend<TLBuilderType, BLBuilderType>::uploadTLAS(
    uint32_t frame,
    const std::vector<TLASInstanceGPU>& gpuInstances
)
{
    if (
        tlas.nodes.size() > TLAS_NODE_CAPACITY ||
        gpuInstances.size() > TLAS_INSTANCE_CAPACITY
    ) {
        throw std::runtime_error("ShaderBvhBackend: TLAS buffer capacity exceeded");
    }

    ensureTlasFrame(frame);

    TlasGpuGroup& slot = tlasFrames[frame];

    slot.nodeBytes = static_cast<VkDeviceSize>(tlas.nodes.size()) * sizeof(TLNodeType);
    slot.instanceBytes = static_cast<VkDeviceSize>(gpuInstances.size()) * sizeof(TLASInstanceGPU);

    if (slot.nodeBytes != 0)
    {
        std::memcpy(
            slot.nodeStaging.mapped,
            tlas.nodes.data(),
            static_cast<size_t>(slot.nodeBytes)
        );
    }

    if (slot.instanceBytes != 0)
    {
        std::memcpy(
            slot.instanceStaging.mapped,
            gpuInstances.data(),
            static_cast<size_t>(slot.instanceBytes)
        );
    }
}

template<typename TLBuilderType, typename BLBuilderType>
void ShaderBvhBackend<TLBuilderType, BLBuilderType>::recordBuild(
    VkCommandBuffer cmd,
    uint32_t frame
)
{
    if (frame >= tlasFrames.size())
        return;

    TlasGpuGroup& slot = tlasFrames[frame];

    VkBufferCopy copies[2]{};
    VkBufferMemoryBarrier barriers[2]{};
    uint32_t count = 0;

    if (slot.nodeBytes != 0)
    {
        copies[count].size = slot.nodeBytes;

        vkCmdCopyBuffer(
            cmd,
            slot.nodeStaging.buffer,
            slot.nodes.buffer,
            1,
            &copies[count]
        );

        barriers[count].sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER;
        barriers[count].srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        barriers[count].dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
        barriers[count].srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barriers[count].dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barriers[count].buffer = slot.nodes.buffer;
        barriers[count].offset = 0;
        barriers[count].size = slot.nodeBytes;
        ++count;
    }

    if (slot.instanceBytes != 0)
    {
        copies[count].size = slot.instanceBytes;

        vkCmdCopyBuffer(
            cmd,
            slot.instanceStaging.buffer,
            slot.instances.buffer,
            1,
            &copies[count]
        );

        barriers[count].sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER;
        barriers[count].srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        barriers[count].dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
        barriers[count].srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barriers[count].dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barriers[count].buffer = slot.instances.buffer;
        barriers[count].offset = 0;
        barriers[count].size = slot.instanceBytes;
        ++count;
    }

    if (count == 0)
        return;

    vkCmdPipelineBarrier(
        cmd,
        VK_PIPELINE_STAGE_TRANSFER_BIT,
        VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
        0,
        0, nullptr,
        count, barriers,
        0, nullptr
    );
}

// =========================================================
// descriptors (bindings 1 to 4 of the global set)
// =========================================================

template<typename TLBuilderType, typename BLBuilderType>
std::vector<AccelerationDescriptorBinding>
ShaderBvhBackend<TLBuilderType, BLBuilderType>::getDescriptorBindings() const
{
    return {
        { 1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_SHADER_STAGE_FRAGMENT_BIT }, // BLAS nodes
        { 2, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_SHADER_STAGE_FRAGMENT_BIT }, // BLAS instances
        { 3, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_SHADER_STAGE_FRAGMENT_BIT }, // TLAS nodes
        { 4, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_SHADER_STAGE_FRAGMENT_BIT }  // TLAS instances
    };
}

template<typename TLBuilderType, typename BLBuilderType>
std::vector<VkDescriptorPoolSize>
ShaderBvhBackend<TLBuilderType, BLBuilderType>::getDescriptorPoolSizes(
    uint32_t setCount
) const
{
    return {
        { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, setCount * 4 }
    };
}

template<typename TLBuilderType, typename BLBuilderType>
void ShaderBvhBackend<TLBuilderType, BLBuilderType>::writeDescriptorSet(
    VkDevice device,
    VkDescriptorSet set,
    uint32_t frame
)
{
    ensureTlasFrame(frame);

    const TlasGpuGroup& slot = tlasFrames[frame];

    const std::array<VkDescriptorBufferInfo, 4> infos = {{
        { blasBuffer->buffer, 0, VK_WHOLE_SIZE },
        { blasInstanceBuffer->buffer, 0, VK_WHOLE_SIZE },
        { slot.nodes.buffer, 0, VK_WHOLE_SIZE },
        { slot.instances.buffer, 0, VK_WHOLE_SIZE }
    }};

    std::array<VkWriteDescriptorSet, 4> writes{};

    for (uint32_t i = 0; i < writes.size(); ++i)
    {
        writes[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        writes[i].dstSet = set;
        writes[i].dstBinding = i + 1;
        writes[i].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        writes[i].descriptorCount = 1;
        writes[i].pBufferInfo = &infos[i];
    }

    vkUpdateDescriptorSets(
        device,
        static_cast<uint32_t>(writes.size()),
        writes.data(),
        0,
        nullptr
    );
}