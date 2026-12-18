#include "AccelerationStructureManager.hpp"

#include <stdexcept>

// This is the only file of the client that needs the BVH widths: the shader BVH
// backend is a template instantiated here with the configured builders.
#include "common/accel/config/accelerationStructureConfig.hpp"
#include "shader_bvh/ShaderBvhBackend.hpp"

AccelerationStructureManager::AccelerationStructureManager(
    const Config::ConfigTable& config,
    BufferManager* bufferManager
) :
    backendType(config.rayTracing.backend)
{
    switch (backendType)
    {
        case Config::RayTracingBackend::ShaderBVH:
            backend = std::make_unique<
                ShaderBvhBackend<DefaultTLASBuilder, DefaultBLASBuilder>
            >(bufferManager);
            break;

        case Config::RayTracingBackend::Hardware:
            // TODO: HardwareRtBackend (5g.4).
            throw std::runtime_error(
                "AccelerationStructureManager: the hardware backend is not implemented yet"
            );
    }
}

AccelerationStructureManager::~AccelerationStructureManager() = default;

void AccelerationStructureManager::createBLASes(
    AssetHandle asset,
    uint64_t vertexAddress,
    uint64_t indexAddress,
    const std::vector<Vertex>& vertices,
    const std::vector<uint32_t>& indices,
    const std::vector<SubMesh>& subMeshes
)
{
    backend->createBLASes(
        asset,
        vertexAddress,
        indexAddress,
        vertices,
        indices,
        subMeshes
    );
}

BLASHandle AccelerationStructureManager::getBLAS(
    const SubMeshKey& key
) const
{
    return backend->getBLAS(key);
}

void AccelerationStructureManager::updateTLAS(
    uint32_t frame,
    const std::vector<AccelerationInstance>& instances
)
{
    backend->updateTLAS(frame, instances);
}

std::vector<AccelerationDescriptorBinding>
AccelerationStructureManager::getDescriptorBindings() const
{
    return backend->getDescriptorBindings();
}

std::vector<VkDescriptorPoolSize>
AccelerationStructureManager::getDescriptorPoolSizes(
    uint32_t setCount
) const
{
    return backend->getDescriptorPoolSizes(setCount);
}

void AccelerationStructureManager::writeDescriptorSet(
    VkDevice device,
    VkDescriptorSet set,
    uint32_t frame
)
{
    backend->writeDescriptorSet(device, set, frame);
}