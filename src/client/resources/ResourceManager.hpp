#pragma once

#include <unordered_map>
#include <memory>
#include <string>

#include "mesh/Mesh.hpp"

#include "material/MaterialManager.hpp"

#include "texture/TextureManager.hpp"
#include "texture/SamplerManager.hpp"

#include "../raytracing/IAccelerationBackend.hpp"
#include "common/accel/config/accelerationStructureConfig.hpp"
#include "../ConfigTable.hpp"

#include "common/assets/AssetStore.hpp"
#include "common/assets/MeshImportData.hpp"

class ResourceManager
{
private:
    VkPhysicalDevice physicalDevice;
    VkDevice device;
    BufferManager* bufferManager;

    SamplerManager samplerManager;

    AssetStore assetStore;

    TextureManager textureManager;
    MaterialManager materialManager;

    std::unique_ptr<IAccelerationBackend> accelerationBackend;

    // OR-ed into the mesh vertex and index buffers. Hardware BLAS builds read
    // those buffers, so they need the acceleration-structure input usage.
    VkBufferUsageFlags meshBufferUsage = 0;

    // The manager keeps every mesh alive until clear(). Batches may also hold a
    // shared_ptr. Unloading a single mesh is not supported.
    std::unordered_map<AssetHandle, std::shared_ptr<Mesh>> meshes;

public:

    ResourceManager(
        VkPhysicalDevice physicalDevice,
        VkDevice device,
        BufferManager* bufferManager,
        const Config::ConfigTable& config
    );

    ~ResourceManager();

    BufferManager* getBufferManager(){
            return bufferManager;
    };

    std::shared_ptr<Mesh> getMesh(const std::string& assetId);

    // Drops every loaded mesh and resets the acceleration backend. A mesh that
    // a caller still holds has no BLAS after this.
    void clear();

    AssetStore& getAssetStore() { return assetStore; }

    TextureManager* getTextureManager() { return &textureManager; }

    MaterialManager* getMaterialManager(){ return &materialManager; }

    IAccelerationBackend* getAccelerationBackend() {
        return accelerationBackend.get();
    }

private:

    std::vector<uint32_t> createMaterials(
        AssetHandle asset,
        const MeshImportData& importData
    );
};