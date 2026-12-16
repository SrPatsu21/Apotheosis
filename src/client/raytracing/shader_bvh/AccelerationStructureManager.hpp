#pragma once

#include <iomanip>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <unordered_map>
#include <vector>
#include <string>

#include "common/accel/AS.hpp"
#include "common/accel/nodes/BLASInstance.hpp"
#include "common/accel/nodes/TLASInstance.hpp"
#include "common/assets/AssetIdentity.hpp"

#include "common/accel/blas/BLASInstanceBuilder.hpp"
#include "common/accel/tlas/TLASBuildInput.hpp"
#include "common/accel/tlas/TLASInstanceBuilder.hpp"

#include "BLASGpuInfo.hpp"
#include "TLASInstanceGPU.hpp"
#include "AccelerationStructureGPU.hpp"

#include "../../resources/mesh/Mesh.hpp"
#include "vulkan_core/BufferManager.hpp"

#include "vulkan_core/VulkanDebugMarker.hpp"

template<
    typename TLBuilderType,
    typename BLBuilderType
>
class AccelerationStructureManager
{
public:

    BufferManager* bufferManager;

    //TODO make an algoritm to calculate the capacity needed
    static constexpr uint32_t BLAS_NODE_CAPACITY = 1000000;
    static constexpr uint32_t BLAS_INSTANCE_CAPACITY = 500000;
    static constexpr uint32_t TLAS_NODE_CAPACITY = 100000;
    static constexpr uint32_t TLAS_INSTANCE_CAPACITY = 50000;

    using TLNodeType = typename TLBuilderType::NodeType;
    using BLNodeType = typename BLBuilderType::NodeType;

    using BLAS = AS<BLNodeType, BLASInstance>;
    using TLAS = AS<TLNodeType, TLASInstance>;

private:

    // A BLAS (shared with the rest of the client) and where it lives on the
    // GPU. One vector keeps the two together; AS::index is the position here.
    struct BLASEntry
    {
        std::shared_ptr<BLAS> blas;
        BLASGpuInfo gpu;
    };

    std::vector<BLASEntry> blases;

    std::unordered_map<
        SubMeshKey, std::shared_ptr<BLAS>,
        SubMeshKeyHasher
    > blasMap;

    TLAS tlas;

    // GPU
    AccelerationStructureGPU* blasBuffer;
    AccelerationStructureGPU* blasInstanceBuffer;
    AccelerationStructureGPU* tlasGPU;
    AccelerationStructureGPU* tlasInstanceGPU;

    uint32_t uploadedBLASCount = 0;

    uint32_t blasNodeCount = 0;
    uint32_t blasInstanceCount = 0;

    void uploadBLAS();

    // TODO: uploadTLAS runs every frame into a single buffer; confirm that
    // BufferManager::uploadBuffer is synchronous with frames in flight.
    void uploadTLAS(
        const std::vector<TLASInstanceGPU>& gpuInstances
    );

public:

    explicit AccelerationStructureManager(
        BufferManager* bufferManager
    );

    ~AccelerationStructureManager();

    AccelerationStructureManager(
        const AccelerationStructureManager&
    ) = delete;

    AccelerationStructureManager& operator=(
        const AccelerationStructureManager&
    ) = delete;

    std::shared_ptr<BLAS> getBLAS(
        const SubMeshKey& key
    ) const;

    // Creates one BLAS per submesh (skipping the ones that already exist) and
    // uploads all new ones in a single pass. The addresses are those of the
    // mesh's vertex and index buffers; the material comes from each submesh.
    void createBLASes(
        AssetHandle asset,
        uint64_t vertexAddress,
        uint64_t indexAddress,
        const std::vector<Vertex>& vertices,
        const std::vector<uint32_t>& indices,
        const std::vector<SubMesh>& subMeshes
    );

    void recreateTLAS(
        const std::vector<TLASBuildInput>& inputs
    );

    // get

    TLAS& getTLAS() { return tlas; }

    const TLAS& getTLAS() const { return tlas; }

    AccelerationStructureGPU* getBLASBuffer() { return blasBuffer; }
    AccelerationStructureGPU* getBLASInstanceBuffer() { return blasInstanceBuffer; }
    AccelerationStructureGPU* getTLASGPU() { return tlasGPU; }
    AccelerationStructureGPU* getTLASInstanceGPU() { return tlasInstanceGPU; }

    // Debug

    template<typename NodeType>
    static void printBVH(
        const std::vector<NodeType>& nodes,
        uint32_t index = 0
    );

    static void printBLAS(
        const BLAS& blas
    );


    static void printTLAS(
        const TLAS& tlas
    );

    template<typename T>
    static void printRawBytes(
        const T& value
    );

    template<typename T>
    static void printVectorRawBytes(
        const std::vector<T>& values
    );
};

// =========================================================
// constructor and destructor
// =========================================================

template<
    typename TLBuilderType,
    typename BLBuilderType
>
AccelerationStructureManager<
    TLBuilderType,
    BLBuilderType
>::AccelerationStructureManager(
    BufferManager* bufferManager
)
    : bufferManager(bufferManager)
{
    if (!bufferManager)
    {
        throw std::invalid_argument(
            "AccelerationStructureManager: "
            "bufferManager is null"
        );
    }

    blasBuffer = new AccelerationStructureGPU();
    blasInstanceBuffer = new AccelerationStructureGPU();

    tlasGPU = new AccelerationStructureGPU();
    tlasInstanceGPU = new AccelerationStructureGPU();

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

    if (vkBindBufferMemory( device, blasInstanceBuffer->buffer, blasInstanceBuffer->memory, 0) != VK_SUCCESS)
        throw std::runtime_error("failed to bind BLAS instance buffer memory!");

    blasInstanceBuffer->address = bufferManager->getBufferDeviceAddress(blasInstanceBuffer->buffer);

    // =====================================================
    // TLAS NODE BUFFER
    // =====================================================

    bufferManager->createBuffer(
        static_cast<VkDeviceSize>(TLAS_NODE_CAPACITY) * sizeof(TLNodeType),
        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
        tlasGPU->buffer
    );

    bufferManager->allocateBufferMemory(tlasGPU->buffer, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, tlasGPU->memory, true);

    if (vkBindBufferMemory(device, tlasGPU->buffer, tlasGPU->memory, 0) != VK_SUCCESS)
        throw std::runtime_error("failed to bind TLAS node buffer memory!");

    tlasGPU->address = bufferManager->getBufferDeviceAddress(tlasGPU->buffer);

    // =====================================================
    // TLAS INSTANCE BUFFER
    // =====================================================

    bufferManager->createBuffer(
        static_cast<VkDeviceSize>(TLAS_INSTANCE_CAPACITY) * sizeof(TLASInstanceGPU),
        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT |VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
        tlasInstanceGPU->buffer
    );

    bufferManager->allocateBufferMemory(tlasInstanceGPU->buffer, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, tlasInstanceGPU->memory, true);

    if (vkBindBufferMemory(device, tlasInstanceGPU->buffer, tlasInstanceGPU->memory, 0) != VK_SUCCESS)
        throw std::runtime_error("failed to bind TLAS instance buffer memory!");

    tlasInstanceGPU->address = bufferManager->getBufferDeviceAddress(tlasInstanceGPU->buffer);
}

template<
    typename TLBuilderType,
    typename BLBuilderType
>
AccelerationStructureManager<
    TLBuilderType,
    BLBuilderType
>::~AccelerationStructureManager()
{
    VkDevice device =
        bufferManager->getDevice();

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

    if (tlasGPU)
    {
        tlasGPU->destroy(device);
        delete tlasGPU;
        tlasGPU = nullptr;
    }

    if (tlasInstanceGPU)
    {
        tlasInstanceGPU->destroy(device);
        delete tlasInstanceGPU;
        tlasInstanceGPU = nullptr;
    }
}

// =========================================================
// getBLAS
// =========================================================

template<
    typename TLBuilderType,
    typename BLBuilderType
>
auto AccelerationStructureManager<
    TLBuilderType,
    BLBuilderType
>::getBLAS(
    const SubMeshKey& key
) const -> std::shared_ptr<BLAS>
{
    auto it = blasMap.find(key);

    if (it == blasMap.end())
        return nullptr;

    return it->second;
}

// =========================================================
// createBLASes
// =========================================================

template<
    typename TLBuilderType,
    typename BLBuilderType
>
void AccelerationStructureManager<
    TLBuilderType,
    BLBuilderType
>::createBLASes(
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
                "AccelerationStructureManager: BLAS of submesh " +
                std::to_string(i) + " contains no nodes"
            );
        }

        blas->index = static_cast<uint32_t>(blases.size());

        BLASEntry entry;
        entry.blas = blas;
        entry.gpu.vertexAddress = vertexAddress;
        entry.gpu.indexAddress = indexAddress;
        entry.gpu.materialIndex = subMeshes[i].materialIndex;

        blases.emplace_back(std::move(entry));
        blasMap.emplace(key, std::move(blas));
    }

    uploadBLAS();
}

// =========================================================
// recreateTLAS
// =========================================================

template<
    typename TLBuilderType,
    typename BLBuilderType
>
void
AccelerationStructureManager<
    TLBuilderType,
    BLBuilderType
>::recreateTLAS(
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

    #ifndef NDEBUG
    for (const TLASBuildInput& input : inputs)
    {
        if (input.blasIndex >= blases.size())
            throw std::runtime_error("TLAS input contains invalid BLAS index");
    }
    #endif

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

    uploadTLAS(gpuInstances);
}

// =========================================================
// upload
// =========================================================

template<
    typename TLBuilderType,
    typename BLBuilderType
>
void
AccelerationStructureManager<
    TLBuilderType,
    BLBuilderType
>::uploadBLAS()
{
    if (uploadedBLASCount >= blases.size())
        return;

    uint32_t nodeOffset = blasNodeCount;

    uint32_t instanceOffset = blasInstanceCount;

    for (
        uint32_t i = uploadedBLASCount;
        i < blases.size();
        ++i
    )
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
            throw std::runtime_error("AccelerationStructureManager: BLAS buffer capacity exceeded");
        }

        nodeOffset += gpu.nodeCount;
        instanceOffset += gpu.instanceCount;

        if (!blas.nodes.empty())
        {
            VkDeviceSize offset =
                static_cast<VkDeviceSize>(
                    gpu.nodeOffset
                ) * sizeof(BLNodeType);

            VkDeviceSize size =
                static_cast<VkDeviceSize>(
                    blas.nodes.size()
                ) * sizeof(BLNodeType);

            bufferManager->uploadBuffer(
                blasBuffer->buffer,
                blas.nodes.data(),
                size,
                offset
            );
        }

        if (!blas.instances.empty())
        {
            VkDeviceSize offset =
                static_cast<VkDeviceSize>(
                    gpu.instanceOffset
                ) * sizeof(BLASInstance);

            VkDeviceSize size =
                static_cast<VkDeviceSize>(
                    blas.instances.size()
                ) * sizeof(BLASInstance);

            bufferManager->uploadBuffer(
                blasInstanceBuffer->buffer,
                blas.instances.data(),
                size,
                offset
            );
        }
    }

    blasNodeCount = nodeOffset;

    blasInstanceCount = instanceOffset;

    uploadedBLASCount = static_cast<uint32_t>(blases.size());
}


template<
    typename TLBuilderType,
    typename BLBuilderType
>
void
AccelerationStructureManager<
    TLBuilderType,
    BLBuilderType
>::uploadTLAS(
    const std::vector<TLASInstanceGPU>& gpuInstances
)
{
    if (
        tlas.nodes.size() > TLAS_NODE_CAPACITY ||
        gpuInstances.size() > TLAS_INSTANCE_CAPACITY
    ) {
        throw std::runtime_error("AccelerationStructureManager: TLAS buffer capacity exceeded");
    }

    if (!tlas.nodes.empty())
    {
        VkDeviceSize size =
            static_cast<VkDeviceSize>(
                tlas.nodes.size()
            ) * sizeof(TLNodeType);

        bufferManager->uploadBuffer(
            tlasGPU->buffer,
            tlas.nodes.data(),
            size,
            0
        );
    }

    if (!gpuInstances.empty())
    {
        VkDeviceSize size =
            static_cast<VkDeviceSize>(
                gpuInstances.size()
            ) * sizeof(TLASInstanceGPU);

        bufferManager->uploadBuffer(
            tlasInstanceGPU->buffer,
            gpuInstances.data(),
            size,
            0
        );
    }
}