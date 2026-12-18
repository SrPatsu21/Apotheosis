#pragma once

#include <memory>

#include "IAccelerationBackend.hpp"
#include "../ConfigTable.hpp"

class BufferManager;

/**
 * Decides how rays are traced (from ConfigTable::rayTracing) and owns the
 * matching backend. The rest of the client talks to this class only.
 *
 * It implements the same interface as the backends and forwards to the active
 * one, so the callers do not know which one that is.
 */
class AccelerationStructureManager final : public IAccelerationBackend
{
public:

    AccelerationStructureManager(
        const Config::ConfigTable& config,
        BufferManager* bufferManager
    );

    ~AccelerationStructureManager() override;

    AccelerationStructureManager(
        const AccelerationStructureManager&
    ) = delete;

    AccelerationStructureManager& operator=(
        const AccelerationStructureManager&
    ) = delete;

    Config::RayTracingBackend getBackendType() const { return backendType; }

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

    void updateTLAS(
        uint32_t frame,
        const std::vector<AccelerationInstance>& instances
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

    Config::RayTracingBackend backendType;
    std::unique_ptr<IAccelerationBackend> backend;
};