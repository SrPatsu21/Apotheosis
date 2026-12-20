#include "ResourceManager.hpp"
#include "../../common/assets/AssimpModelLoader.hpp"
#include "../raytracing/AccelerationBackendFactory.hpp"

#include <stdexcept>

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
        1024
    ),
    materialManager(
        device,
        bufferManager,
        &textureManager,
        1024,
        1024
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

std::shared_ptr<Mesh> ResourceManager::getMesh(
    const std::string& assetId
)
{
    const AssetHandle asset = assetStore.resolve(assetId);

    auto [it, inserted] = meshes.try_emplace(asset);

    if (!inserted)
    {
        if (auto mesh = it->second.lock())
            return mesh;
    }

    MeshImportData importData =
        AssimpModelLoader::load(assetStore.modelPathOf(asset).string());

    std::shared_ptr<Mesh> mesh =
        std::make_shared<Mesh>(
            device,
            bufferManager,
            importData.vertices,
            importData.indices,
            importData.subMeshes,
            asset,
            meshBufferUsage
        );

    std::vector<uint32_t> materialIndices;
    materialIndices.resize(importData.materials.size());

    for (uint32_t i = 0; i < importData.materials.size(); i++)
    {
        const auto& materialData = importData.materials[i];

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
                mesh.get(),
                i,
                material
            );
    }

    for (uint32_t i = 0; i < importData.subMeshes.size(); i++)
    {
        uint32_t assimpMaterialIndex = importData.subMeshes[i].materialIndex;

        if (assimpMaterialIndex >= materialIndices.size())
            throw std::runtime_error("Invalid material index in imported SubMesh");

        importData.subMeshes[i].materialIndex = materialIndices[assimpMaterialIndex];
    }


    mesh->setSubMeshes(importData.subMeshes);

    accelerationBackend->createBLASes(
        asset,
        mesh->getVertexDeviceAddress(),
        mesh->getIndexDeviceAddress(),
        importData.vertices,
        importData.indices,
        mesh->getSubMeshes()
    );
    meshes[asset] = mesh;

    return mesh;
}

ResourceManager::~ResourceManager(){
    accelerationBackend.reset();
}