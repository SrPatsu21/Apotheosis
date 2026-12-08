#pragma once

#include <vector>
#include <memory>

#include "VertexBufferManager.hpp"
#include "IndexBufferManager.hpp"
#include "common/geometry/SubMesh.hpp"
#include "common/assets/AssetIdentity.hpp"

class Mesh
{
protected:
    std::unique_ptr<VertexBufferManager> vertexBufferManager;
    std::unique_ptr<IndexBufferManager> indexBufferManager;

    uint64_t vertexAddress;
    uint64_t indexAddress;

    AssetHandle asset;
    std::vector<SubMesh> subMeshes;

public:

    Mesh(
        VkDevice device,
        BufferManager* bufferManager,
        const std::vector<Vertex>& vertices,
        const std::vector<uint32_t>& indices,
        const std::vector<SubMesh>& subMeshes,
        AssetHandle asset
    );

    ~Mesh() = default;

    Mesh(const Mesh&) = delete;
    Mesh& operator=(const Mesh&) = delete;

    Mesh(Mesh&&) noexcept = delete;
    Mesh& operator=(Mesh&&) noexcept = delete;

    // TODO: Two-phase initialization. Pass final SubMeshes to the constructor and
    // remove this setter.
    // TODO: Mesh does not know the BLAS of each of its submeshes. Batches need it
    // to build the TLAS (one entry per instance and submesh).
    void setSubMeshes(
        const std::vector<SubMesh>& subMeshes
    )
    {
        this->subMeshes = subMeshes;
    }

    VkBuffer getIndexBuffer() const { return indexBufferManager->getIndexBuffer(); }
    VkBuffer getVertexBuffer() const { return vertexBufferManager->getVertexBuffer(); }
    const std::vector<SubMesh>& getSubMeshes() const { return subMeshes; }
    uint64_t getIndexDeviceAddress() const { return indexAddress; }
    uint64_t getVertexDeviceAddress() const { return vertexAddress; }
    AssetHandle getAssetHandle() const { return asset; }
};