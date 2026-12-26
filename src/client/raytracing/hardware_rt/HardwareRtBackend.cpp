#include "HardwareRtBackend.hpp"

#include <cstring>
#include <stdexcept>
#include <string>

#include "../HardwareRtTypes.hpp"
#include "vulkan_core/BufferManager.hpp"

namespace
{
    void check(VkResult result, const char* what)
    {
        if (result != VK_SUCCESS)
            throw std::runtime_error(std::string("HardwareRtBackend: ") + what);
    }
}

// =========================================================
// constructor and destructor
// =========================================================

HardwareRtBackend::HardwareRtBackend(
    VkPhysicalDevice physicalDevice,
    BufferManager* bufferManager
) :
    device(bufferManager ? bufferManager->getDevice() : VK_NULL_HANDLE),
    bufferManager(bufferManager)
{
    if (!bufferManager)
        throw std::invalid_argument("HardwareRtBackend: bufferManager is null");

    functions.load(device);

    // Scratch buffers must start at this alignment.
    VkPhysicalDeviceAccelerationStructurePropertiesKHR properties{};
    properties.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_PROPERTIES_KHR;

    VkPhysicalDeviceProperties2 properties2{};
    properties2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2;
    properties2.pNext = &properties;

    vkGetPhysicalDeviceProperties2(physicalDevice, &properties2);

    scratchAlignment = properties.minAccelerationStructureScratchOffsetAlignment;

    if (scratchAlignment == 0)
        scratchAlignment = 1;
}

HardwareRtBackend::~HardwareRtBackend()
{
    clear();

    for (FrameResources& frame : frames)
        destroyFrame(frame);
}

void HardwareRtBackend::clear()
{
    for (BLASEntry& entry : blases)
    {
        if (entry.handle != VK_NULL_HANDLE)
            functions.destroyAccelerationStructure(device, entry.handle, nullptr);

        if (entry.buffer != VK_NULL_HANDLE)
            vkDestroyBuffer(device, entry.buffer, nullptr);

        if (entry.memory != VK_NULL_HANDLE)
            vkFreeMemory(device, entry.memory, nullptr);
    }

    blases.clear();
    blasMap.clear();

    // The TLAS objects stay (descriptors point at them). A later recordBuild
    // rebuilds them; until then they must not reference the BLAS just freed.
    for (FrameResources& frame : frames)
        frame.instanceCount = 0;
}

// =========================================================
// helpers
// =========================================================

VkDeviceAddress HardwareRtBackend::alignScratch(
    VkDeviceAddress address
) const
{
    return (address + scratchAlignment - 1) / scratchAlignment * scratchAlignment;
}

HardwareRtBackend::HostBuffer HardwareRtBackend::createHostBuffer(
    VkDeviceSize size,
    VkBufferUsageFlags usage
)
{
    HostBuffer result;

    bufferManager->createBuffer(
        size,
        usage | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
        result.buffer
    );

    bufferManager->allocateBufferMemory(
        result.buffer,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
        result.memory,
        true
    );

    check(
        vkBindBufferMemory(device, result.buffer, result.memory, 0),
        "failed to bind host buffer memory"
    );

    check(
        vkMapMemory(device, result.memory, 0, VK_WHOLE_SIZE, 0, &result.mapped),
        "failed to map host buffer memory"
    );

    result.address = bufferManager->getBufferDeviceAddress(result.buffer);

    return result;
}

void HardwareRtBackend::destroyHostBuffer(
    HostBuffer& buffer
)
{
    if (buffer.mapped)
        vkUnmapMemory(device, buffer.memory);

    if (buffer.buffer != VK_NULL_HANDLE)
        vkDestroyBuffer(device, buffer.buffer, nullptr);

    if (buffer.memory != VK_NULL_HANDLE)
        vkFreeMemory(device, buffer.memory, nullptr);

    buffer = HostBuffer{};
}

// =========================================================
// BLAS
// =========================================================

HardwareRtBackend::BLASEntry HardwareRtBackend::buildBLAS(
    uint64_t vertexAddress,
    uint64_t indexAddress,
    uint32_t vertexCount,
    const SubMesh& subMesh
)
{
    const uint32_t primitiveCount = subMesh.indexCount / 3;

    // The geometry is not marked opaque: every triangle that is hit is reported
    // to the shader, which decides from the material (alpha) whether it blocks
    // the light.
    VkAccelerationStructureGeometryKHR geometry{};
    geometry.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR;
    geometry.geometryType = VK_GEOMETRY_TYPE_TRIANGLES_KHR;
    geometry.flags = VK_GEOMETRY_NO_DUPLICATE_ANY_HIT_INVOCATION_BIT_KHR;

    VkAccelerationStructureGeometryTrianglesDataKHR& triangles = geometry.geometry.triangles;
    triangles.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_TRIANGLES_DATA_KHR;
    triangles.vertexFormat = VK_FORMAT_R32G32B32_SFLOAT; // position is the first member of Vertex
    triangles.vertexData.deviceAddress = vertexAddress;
    triangles.vertexStride = sizeof(Vertex);
    triangles.maxVertex = vertexCount - 1;
    triangles.indexType = VK_INDEX_TYPE_UINT32;
    triangles.indexData.deviceAddress = indexAddress;

    VkAccelerationStructureBuildGeometryInfoKHR buildInfo{};
    buildInfo.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR;
    buildInfo.type = VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR;
    buildInfo.flags = VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR;
    buildInfo.mode = VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR;
    buildInfo.geometryCount = 1;
    buildInfo.pGeometries = &geometry;

    VkAccelerationStructureBuildSizesInfoKHR sizes{};
    sizes.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR;

    functions.getBuildSizes(
        device,
        VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR,
        &buildInfo,
        &primitiveCount,
        &sizes
    );

    BLASEntry entry;

    // Storage of the structure
    entry.buffer = bufferManager->createDeviceBuffer(
        sizes.accelerationStructureSize,
        VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT_KHR,
        entry.memory,
        nullptr
    );

    VkAccelerationStructureCreateInfoKHR createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_CREATE_INFO_KHR;
    createInfo.buffer = entry.buffer;
    createInfo.offset = 0;
    createInfo.size = sizes.accelerationStructureSize;
    createInfo.type = VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR;

    check(
        functions.createAccelerationStructure(device, &createInfo, nullptr, &entry.handle),
        "failed to create BLAS"
    );

    // Scratch memory, only needed while it builds
    VkDeviceMemory scratchMemory = VK_NULL_HANDLE;
    VkDeviceAddress scratchAddress = 0;

    VkBuffer scratchBuffer = bufferManager->createDeviceBuffer(
        sizes.buildScratchSize + scratchAlignment,
        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
        scratchMemory,
        &scratchAddress
    );

    buildInfo.dstAccelerationStructure = entry.handle;
    buildInfo.scratchData.deviceAddress = alignScratch(scratchAddress);

    VkAccelerationStructureBuildRangeInfoKHR range{};
    range.primitiveCount = primitiveCount;
    range.primitiveOffset = subMesh.firstIndex * static_cast<uint32_t>(sizeof(uint32_t));

    const VkAccelerationStructureBuildRangeInfoKHR* ranges[] = { &range };

    VkCommandBuffer cmd = bufferManager->beginImmediate();

    functions.cmdBuild(cmd, 1, &buildInfo, ranges);

    bufferManager->endImmediate(); // blocks until the build is done

    vkDestroyBuffer(device, scratchBuffer, nullptr);
    vkFreeMemory(device, scratchMemory, nullptr);

    VkAccelerationStructureDeviceAddressInfoKHR addressInfo{};
    addressInfo.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_DEVICE_ADDRESS_INFO_KHR;
    addressInfo.accelerationStructure = entry.handle;

    entry.address = functions.getDeviceAddress(device, &addressInfo);

    entry.vertexAddress = vertexAddress;
    entry.indexAddress = indexAddress;
    entry.materialIndex = subMesh.materialIndex;
    entry.firstTriangle = subMesh.firstIndex / 3;

    return entry;
}

void HardwareRtBackend::createBLASes(
    AssetHandle asset,
    uint64_t vertexAddress,
    uint64_t indexAddress,
    const std::vector<Vertex>& vertices,
    const std::vector<uint32_t>& /*indices*/,
    const std::vector<SubMesh>& subMeshes
)
{
    for (uint32_t i = 0; i < static_cast<uint32_t>(subMeshes.size()); ++i)
    {
        const SubMeshKey key{ asset, i };

        if (blasMap.find(key) != blasMap.end())
            continue;

        // An empty submesh has no triangles to trace, so it gets no BLAS.
        if (subMeshes[i].indexCount < 3)
            continue;

        // Indices are global (see the importer), so no vertex offset is applied.
        if (subMeshes[i].vertexOffset != 0)
            throw std::runtime_error("HardwareRtBackend: SubMesh.vertexOffset must be 0");

        BLASEntry entry = buildBLAS(
            vertexAddress,
            indexAddress,
            static_cast<uint32_t>(vertices.size()),
            subMeshes[i]
        );

        const BLASHandle handle = static_cast<BLASHandle>(blases.size());

        blases.emplace_back(entry);
        blasMap.emplace(key, handle);
    }
}

BLASHandle HardwareRtBackend::getBLAS(
    const SubMeshKey& key
) const
{
    auto it = blasMap.find(key);

    if (it == blasMap.end())
        return INVALID_BLAS;

    return it->second;
}

// =========================================================
// TLAS (one per frame in flight)
// =========================================================

void HardwareRtBackend::ensureFrame(
    uint32_t frame
)
{
    while (frames.size() <= frame)
    {
        frames.emplace_back();
        createFrame(frames.back());
    }
}

void HardwareRtBackend::createFrame(
    FrameResources& frame
)
{
    // Sizes for the largest TLAS this backend accepts.
    VkAccelerationStructureGeometryKHR geometry{};
    geometry.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR;
    geometry.geometryType = VK_GEOMETRY_TYPE_INSTANCES_KHR;
    geometry.geometry.instances.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_INSTANCES_DATA_KHR;
    geometry.geometry.instances.arrayOfPointers = VK_FALSE;

    VkAccelerationStructureBuildGeometryInfoKHR buildInfo{};
    buildInfo.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR;
    buildInfo.type = VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR;
    buildInfo.flags = VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_BUILD_BIT_KHR;
    buildInfo.mode = VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR;
    buildInfo.geometryCount = 1;
    buildInfo.pGeometries = &geometry;

    const uint32_t maxInstances = TLAS_INSTANCE_CAPACITY;

    VkAccelerationStructureBuildSizesInfoKHR sizes{};
    sizes.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR;

    functions.getBuildSizes(
        device,
        VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR,
        &buildInfo,
        &maxInstances,
        &sizes
    );

    frame.tlasBuffer = bufferManager->createDeviceBuffer(
        sizes.accelerationStructureSize,
        VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT_KHR,
        frame.tlasMemory,
        nullptr
    );

    VkAccelerationStructureCreateInfoKHR createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_CREATE_INFO_KHR;
    createInfo.buffer = frame.tlasBuffer;
    createInfo.offset = 0;
    createInfo.size = sizes.accelerationStructureSize;
    createInfo.type = VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR;

    check(
        functions.createAccelerationStructure(device, &createInfo, nullptr, &frame.tlas),
        "failed to create TLAS"
    );

    VkDeviceAddress scratchAddress = 0;

    frame.scratchBuffer = bufferManager->createDeviceBuffer(
        sizes.buildScratchSize + scratchAlignment,
        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
        frame.scratchMemory,
        &scratchAddress
    );

    frame.scratchAddress = alignScratch(scratchAddress);

    frame.instances = createHostBuffer(
        static_cast<VkDeviceSize>(TLAS_INSTANCE_CAPACITY) * sizeof(VkAccelerationStructureInstanceKHR),
        VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR
    );

    frame.metadata = createHostBuffer(
        static_cast<VkDeviceSize>(TLAS_INSTANCE_CAPACITY) * sizeof(HardwareInstanceMetadata),
        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT
    );
}

void HardwareRtBackend::destroyFrame(
    FrameResources& frame
)
{
    destroyHostBuffer(frame.instances);
    destroyHostBuffer(frame.metadata);

    if (frame.tlas != VK_NULL_HANDLE)
        functions.destroyAccelerationStructure(device, frame.tlas, nullptr);

    if (frame.tlasBuffer != VK_NULL_HANDLE)
        vkDestroyBuffer(device, frame.tlasBuffer, nullptr);

    if (frame.tlasMemory != VK_NULL_HANDLE)
        vkFreeMemory(device, frame.tlasMemory, nullptr);

    if (frame.scratchBuffer != VK_NULL_HANDLE)
        vkDestroyBuffer(device, frame.scratchBuffer, nullptr);

    if (frame.scratchMemory != VK_NULL_HANDLE)
        vkFreeMemory(device, frame.scratchMemory, nullptr);

    frame = FrameResources{};
}

void HardwareRtBackend::updateTLAS(
    uint32_t frameIndex,
    const std::vector<AccelerationInstance>& instances
)
{
    if (instances.size() > TLAS_INSTANCE_CAPACITY)
        throw std::runtime_error("HardwareRtBackend: TLAS capacity exceeded");

    ensureFrame(frameIndex);

    FrameResources& frame = frames[frameIndex];

    auto* gpuInstances = static_cast<VkAccelerationStructureInstanceKHR*>(frame.instances.mapped);
    auto* metadata = static_cast<HardwareInstanceMetadata*>(frame.metadata.mapped);

    for (uint32_t i = 0; i < static_cast<uint32_t>(instances.size()); ++i)
    {
        const AccelerationInstance& instance = instances[i];

        if (instance.blas >= blases.size())
            throw std::runtime_error("HardwareRtBackend: instance refers to an invalid BLAS");

        const BLASEntry& blas = blases[instance.blas];

        VkAccelerationStructureInstanceKHR out{};
        toRowMajor3x4(instance.transform, out.transform.matrix);
        out.instanceCustomIndex = i; // index into the metadata buffer
        out.mask = 0xFF;
        out.instanceShaderBindingTableRecordOffset = 0;
        out.flags = VK_GEOMETRY_INSTANCE_TRIANGLE_FACING_CULL_DISABLE_BIT_KHR;
        out.accelerationStructureReference = blas.address;

        gpuInstances[i] = out;

        HardwareInstanceMetadata data{};
        data.vertexAddress = blas.vertexAddress;
        data.indexAddress = blas.indexAddress;
        data.materialIndex = blas.materialIndex;
        data.firstTriangle = blas.firstTriangle;

        metadata[i] = data;
    }

    frame.instanceCount = static_cast<uint32_t>(instances.size());
}

void HardwareRtBackend::recordBuild(
    VkCommandBuffer cmd,
    uint32_t frameIndex
)
{
    ensureFrame(frameIndex);

    FrameResources& frame = frames[frameIndex];

    VkAccelerationStructureGeometryKHR geometry{};
    geometry.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR;
    geometry.geometryType = VK_GEOMETRY_TYPE_INSTANCES_KHR;
    geometry.geometry.instances.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_INSTANCES_DATA_KHR;
    geometry.geometry.instances.arrayOfPointers = VK_FALSE;
    geometry.geometry.instances.data.deviceAddress = frame.instances.address;

    VkAccelerationStructureBuildGeometryInfoKHR buildInfo{};
    buildInfo.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR;
    buildInfo.type = VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR;
    buildInfo.flags = VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_BUILD_BIT_KHR;
    buildInfo.mode = VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR;
    buildInfo.dstAccelerationStructure = frame.tlas;
    buildInfo.geometryCount = 1;
    buildInfo.pGeometries = &geometry;
    buildInfo.scratchData.deviceAddress = frame.scratchAddress;

    // Built even with no instance, so the TLAS the shader reads is always valid.
    VkAccelerationStructureBuildRangeInfoKHR range{};
    range.primitiveCount = frame.instanceCount;

    const VkAccelerationStructureBuildRangeInfoKHR* ranges[] = { &range };

    functions.cmdBuild(cmd, 1, &buildInfo, ranges);

    // The fragment shaders of this frame read the TLAS through ray query.
    VkMemoryBarrier barrier{};
    barrier.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
    barrier.srcAccessMask = VK_ACCESS_ACCELERATION_STRUCTURE_WRITE_BIT_KHR;
    barrier.dstAccessMask = VK_ACCESS_ACCELERATION_STRUCTURE_READ_BIT_KHR;

    vkCmdPipelineBarrier(
        cmd,
        VK_PIPELINE_STAGE_ACCELERATION_STRUCTURE_BUILD_BIT_KHR,
        VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
        0,
        1, &barrier,
        0, nullptr,
        0, nullptr
    );
}

// =========================================================
// descriptors (bindings 1 and 2 of the global set)
// =========================================================

std::vector<AccelerationDescriptorBinding> HardwareRtBackend::getDescriptorBindings() const
{
    return {
        { 1, VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR, VK_SHADER_STAGE_FRAGMENT_BIT }, // TLAS
        { 2, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_SHADER_STAGE_FRAGMENT_BIT }              // instance metadata
    };
}

std::vector<VkDescriptorPoolSize> HardwareRtBackend::getDescriptorPoolSizes(
    uint32_t setCount
) const
{
    return {
        { VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR, setCount },
        { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, setCount }
    };
}

void HardwareRtBackend::writeDescriptorSet(
    VkDevice device,
    VkDescriptorSet set,
    uint32_t frameIndex
)
{
    ensureFrame(frameIndex);

    const FrameResources& frame = frames[frameIndex];

    VkWriteDescriptorSetAccelerationStructureKHR accelerationWrite{};
    accelerationWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR;
    accelerationWrite.accelerationStructureCount = 1;
    accelerationWrite.pAccelerationStructures = &frame.tlas;

    VkDescriptorBufferInfo metadataInfo{};
    metadataInfo.buffer = frame.metadata.buffer;
    metadataInfo.offset = 0;
    metadataInfo.range = VK_WHOLE_SIZE;

    VkWriteDescriptorSet writes[2]{};

    writes[0].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    writes[0].pNext = &accelerationWrite;
    writes[0].dstSet = set;
    writes[0].dstBinding = 1;
    writes[0].descriptorCount = 1;
    writes[0].descriptorType = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR;

    writes[1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    writes[1].dstSet = set;
    writes[1].dstBinding = 2;
    writes[1].descriptorCount = 1;
    writes[1].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    writes[1].pBufferInfo = &metadataInfo;

    vkUpdateDescriptorSets(device, 2, writes, 0, nullptr);
}