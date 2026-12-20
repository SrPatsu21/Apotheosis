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

    // TODO: Models are never unloaded individually (removing one costs more than
    // keeping it). Replace the weak_ptr map and CleanupMaps() with plain owning
    // storage plus a single clear-all path, and make the acceleration manager
    // reset its offsets and counters on clear.
    std::unordered_map<AssetHandle, std::weak_ptr<Mesh>> meshes;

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

    // TODO: getMesh does too much (import, GPU upload, materials, material index
    // remapping, BLAS creation). Split it into stages.
    // TODO: The Mesh is created before its SubMeshes get their final material
    // indices (two-phase init through setSubMeshes). Remap before constructing it.
    std::shared_ptr<Mesh> getMesh(const std::string& assetId);

    AssetStore& getAssetStore() { return assetStore; }

    TextureManager* getTextureManager() { return &textureManager; }

    MaterialManager* getMaterialManager(){ return &materialManager; }

    IAccelerationBackend* getAccelerationBackend() {
        return accelerationBackend.get();
    }

    template<typename Map>
    void CleanupMap(Map& map)
    {
        std::erase_if(map, [](const auto& item) {
            return item.second.expired();
        });
    }

    void CleanupMaps();
};