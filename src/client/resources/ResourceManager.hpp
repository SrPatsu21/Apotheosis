#pragma once

#include <unordered_map>
#include <memory>
#include <string>

#include "mesh/Mesh.hpp"
#include "AssimpModelLoader.hpp"

#include "material/MaterialManager.hpp"

#include "texture/TextureManager.hpp"
#include "texture/SamplerManager.hpp"

#include "../raytracing/shader_bvh/AccelerationStructureManager.hpp"
#include "common/accel/config/accelerationStructureConfig.hpp"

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

    AccelerationStructureManager<DefaultTLASBuilder, DefaultBLASBuilder>* accelerationStructureManager;

    // TODO: Models are never unloaded individually (removing one costs more than
    // keeping it). Replace the weak_ptr map and CleanupMaps() with plain owning
    // storage plus a single clear-all path, and make the acceleration manager
    // reset its offsets and counters on clear.
    std::unordered_map<AssetHandle, std::weak_ptr<Mesh>> meshes;

    static void buildPrimitiveRefs(
        const Mesh& mesh,
        std::vector<PrimitiveRef>& primitives
    );

public:

    ResourceManager(
        VkPhysicalDevice physicalDevice,
        VkDevice device,
        BufferManager* bufferManager
    );

    ~ResourceManager();

    BufferManager* getBufferManager(){
            return bufferManager;
    };

    // TODO: getMesh does too much (import, GPU upload, materials, material index
    // remapping, BLAS creation). Split it into stages.
    // TODO: BLAS is created per Mesh. It must be created per SubMesh, keyed by
    // (asset, submesh index).
    // TODO: The Mesh is created before its SubMeshes get their final material
    // indices (two-phase init through setSubMeshes). Remap before constructing it.
    std::shared_ptr<Mesh> getMesh(const std::string& assetId);

    AssetStore& getAssetStore() { return assetStore; }

    TextureManager* getTextureManager() { return &textureManager; }

    MaterialManager* getMaterialManager(){ return &materialManager; }

    AccelerationStructureManager<DefaultTLASBuilder, DefaultBLASBuilder>* getAccelerationStructureManager(){
        return accelerationStructureManager;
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