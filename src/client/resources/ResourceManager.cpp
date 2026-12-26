#include "ResourceManager.hpp"
#include "../../common/assets/AssimpModelLoader.hpp"
#include "../raytracing/AccelerationBackendFactory.hpp"

#include <stdexcept>

namespace
{
    std::vector<SubMesh> remapSubMeshes(
        const MeshImportData& importData,
        const std::vector<uint32_t>& materialIndices
    )
    {
        std::vector<SubMesh> subMeshes = importData.subMeshes;

        for (SubMesh& subMesh : subMeshes)
        {
            if (subMesh.materialIndex >= materialIndices.size())
                throw std::runtime_error("Invalid material index in imported SubMesh");

            subMesh.materialIndex = materialIndices[subMesh.materialIndex];
        }

        return subMeshes;
    }
}

ResourceManager::ResourceManager(
    VkPhysicalDevice physicalDevice,
    VkDevice device,
    BufferManager* bufferManager,
    const Config::ConfigTable& config
) :
    physicalDevice(physicalDevice),
    device(device),
    bufferManager(bufferManager),
    samplerManager(physicalDevice, device),
    textureManager(
        physicalDevice,
        device,
        bufferManager,
        &samplerManager,
        config.resources.maxTextures
    ),
    materialManager(
        device,
        bufferManager,
        &textureManager,
        config.resources.maxMaterials,
        config.resources.maxTextures
    )
{
    accelerationBackend = AccelerationBackendFactory::create(
        config,
        physicalDevice,
        bufferManager
    );

    if (config.rayTracing.backend == Config::RayTracingBackend::Hardware)
        meshBufferUsage = VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR;
}

std::vector<uint32_t> ResourceManager::createMaterials(
    AssetHandle asset,
    const MeshImportData& importData
)
{
    std::vector<uint32_t> materialIndices(importData.materials.size());

    for (uint32_t i = 0; i < importData.materials.size(); ++i)
    {
        const MaterialImportData& materialData = importData.materials[i];

        MaterialData material{};

        material.baseColorFactor = materialData.baseColorFactor;
        material.metallicFactor = materialData.metallicFactor;
        material.roughnessFactor = materialData.roughnessFactor;

        material.alphaMode = static_cast<MaterialData::AlphaMode>(materialData.alphaMode);
        material.alphaCutoff = materialData.alphaCutoff;
        material.doubleSided = materialData.doubleSided ? 1u : 0u;

        if (!materialData.baseColorPath.empty())
            material.baseColor = textureManager.createTexture(materialData.baseColorPath);

        if (!materialData.normalPath.empty())
            material.normal = textureManager.createTexture(materialData.normalPath);

        if (!materialData.metallicRoughnessPath.empty())
            material.metallicRoughness = textureManager.createTexture(materialData.metallicRoughnessPath);

        materialIndices[i] =
            materialManager.createMaterial(
                asset,
                i,
                material
            );
    }

    return materialIndices;
}

Mesh* ResourceManager::getMesh(
    const std::string& assetId
)
{
    const AssetHandle asset = assetStore.resolve(assetId);

    if (const auto found = meshes.find(asset); found != meshes.end())
        return found->second.get();

    const MeshImportData importData =
        AssimpModelLoader::load(assetStore.modelPathOf(asset).string());

    const std::vector<uint32_t> materialIndices = createMaterials(asset, importData);
    const std::vector<SubMesh> subMeshes = remapSubMeshes(importData, materialIndices);

    auto mesh = std::make_unique<Mesh>(
        device,
        bufferManager,
        importData.vertices,
        importData.indices,
        subMeshes,
        asset,
        meshBufferUsage
    );

    Mesh* raw = mesh.get();

    accelerationBackend->createBLASes(
        asset,
        raw->getVertexDeviceAddress(),
        raw->getIndexDeviceAddress(),
        importData.vertices,
        importData.indices,
        raw->getSubMeshes()
    );

    meshes.emplace(asset, std::move(mesh));

    return raw;
}

void ResourceManager::clear()
{
    // BLAS objects still name the mesh buffers. Wait, drop the BLAS, then the meshes.
    vkDeviceWaitIdle(device);

    if (accelerationBackend)
        accelerationBackend->clear();

    meshes.clear();
}

ResourceManager::~ResourceManager()
{
    clear();
}
