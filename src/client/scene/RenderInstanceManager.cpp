#include "RenderInstanceManager.hpp"
#include "../resources/mesh/Mesh.hpp"
#include "instance/RenderInstance.hpp"
#include "instance/InstanceData.hpp"
#include "../render/RenderBatch.hpp"
#include <utility>

// ========================
// RenderInstanceManager
// ========================

RenderInstanceManager::RenderInstanceManager(
    ResourceManager* resourceManager
)
    : resourceManager(resourceManager)
{
    batches_map.clear();
    batches_sorted.clear();
    instances.clear();
}

RenderInstanceRegistration* RenderInstanceManager::createRenderInstance(
    std::shared_ptr<Mesh> mesh
){
    instances.emplace_back();

    RenderInstance& instance = instances.back();

    RenderInstanceRegistration* registration = new RenderInstanceRegistration{
        instances.size() - 1
    };

    instance.renderInstanceRegistration = registration;

    try
    {
        addInstance(
            mesh,
            &instance
        );
    }
    catch (...)
    {
        delete registration;
        instances.pop_back();
        throw;
    }

    return registration;
}

bool RenderInstanceManager::removeRenderInstance(
    RenderInstanceRegistration* registration
){
    RenderInstance& instance = instances[registration->indexInVector];
    if(removeInstance(&instance)){
        size_t index = registration->indexInVector;
        size_t last = instances.size() - 1;

        //* swap
        if (index != last)
        {
            instances[index] = std::move(instances[last]);
            instances[index].renderInstanceRegistration->indexInVector = index;
        }

        instances.pop_back();
        return true;
    };
    return false;
};

void RenderInstanceManager::addInstance(
    std::shared_ptr<Mesh> mesh,
    RenderInstance* instance
) {
    instance->getRegistrations().reserve(mesh->getSubMeshes().size());

    const std::vector<SubMesh>& meshes = mesh->getSubMeshes();
    MaterialManager* materialManager = resourceManager->getMaterialManager();
    for (size_t i = 0; i < meshes.size(); i++)
    {
        const MaterialCPU* material = materialManager->getMaterial(meshes[i].materialIndex);

        GraphicsPipelineManager::PipelineFlags pipelineFlags =
            GraphicsPipelineManager::PIPE_TOPO_TRIANGLES |
            GraphicsPipelineManager::PIPE_DEPTH_TEST;

        switch (material->alphaMode)
        {
            case MaterialData::AlphaMode::OPAQUE_MODE:
                pipelineFlags |=
                    GraphicsPipelineManager::PIPE_CULL_BACK |
                    GraphicsPipelineManager::PIPE_DEPTH_WRITE;
                break;

            case MaterialData::AlphaMode::MASK_MODE:
                pipelineFlags |=
                    GraphicsPipelineManager::PIPE_CULL_BACK |
                    GraphicsPipelineManager::PIPE_DEPTH_WRITE |
                    GraphicsPipelineManager::PIPE_ALPHA_TEST;
                break;

            case MaterialData::AlphaMode::BLEND_MODE:
                pipelineFlags |=
                    GraphicsPipelineManager::PIPE_CULL_NONE |
                    GraphicsPipelineManager::PIPE_BLEND;
                break;
        }

        BatchKey key;
        key.mesh = mesh;
        key.subMeshIndex = static_cast<uint32_t>(i);
        key.material = meshes[i].materialIndex;
        key.pipelineFlags = pipelineFlags;

        auto it = batches_map.find(key);

        if (it != batches_map.end())
        {
            it->second->addInstance(instance);
        }
        else {
            auto batch = std::make_unique<RenderBatch>(key);
            auto* batchPtr = batch.get();

            auto blas = resourceManager->getAccelerationStructureManager()->getBLAS(
                SubMeshKey{ mesh->getAssetHandle(), key.subMeshIndex }
            );

            if (!blas && meshes[i].indexCount >= 3)
                throw std::runtime_error("RenderInstanceManager: submesh has no BLAS");


            batchPtr->setBLAS(std::move(blas));

            batches_map.emplace(key, std::move(batch));

            batchPtr->addInstance(instance);

            batches_dirty = true;
        }
    }
}

bool RenderInstanceManager::removeInstance(
    RenderInstance* instance
)
{
    auto registrations = instance->getRegistrations();
    for (size_t i = 0; i < registrations.size(); i++)
    {
        RenderBatch* batch = registrations[i].renderBatch;

        if (!batch)
            return false;

        BatchKey key = batch->getKey();

        batch->removeInstance(
            instance,
            registrations[i].indexInBatch
        );

        if (batch->empty())
        {
            batches_map.erase(key);
            batches_dirty = true;
        }
    }
    return true;

}

void RenderInstanceManager::rebuildSortedBatches()
{
    if (!batches_dirty)
        return;

    batches_sorted.clear();
    batches_sorted.reserve(batches_map.size());

    for (auto& [key, batch] : batches_map)
        batches_sorted.push_back(batch.get());

    // Draw-order bucket: 0 = opaque, 1 = alpha test (mask), 2 = blend
    auto getType = [](const RenderBatch* batch)
    {
        const auto flags = batch->getKey().pipelineFlags;

        if (flags & GraphicsPipelineManager::PIPE_BLEND)
            return 2;

        if (flags & GraphicsPipelineManager::PIPE_ALPHA_TEST)
            return 1;

        return 0;
    };

    std::stable_sort(
        batches_sorted.begin(),
        batches_sorted.end(),
        [&](const RenderBatch* a, const RenderBatch* b)
        {
            return getType(a) < getType(b);
        }
    );

    // Count batches per bucket. The vector is sorted, so buckets are contiguous.
    // An empty bucket gives start == end, so a range is never lost.
    uint32_t opaqueCount = 0;
    uint32_t maskCount = 0;
    uint32_t blendCount = 0;

    for (const RenderBatch* batch : batches_sorted)
    {
        switch (getType(batch))
        {
            case 0: opaqueCount++; break;
            case 1: maskCount++;   break;
            case 2: blendCount++;  break;
        }
    }

    batchRanges.opaqueStart = 0;
    batchRanges.maskStart = opaqueCount;
    batchRanges.blendStart = opaqueCount + maskCount;
    batchRanges.end = opaqueCount + maskCount + blendCount;

#ifndef NDEBUG
    std::cout << "batches map: " << batches_map.size()
              << " batch sorted: " << batches_sorted.size()
              << " | opaque: " << opaqueCount
              << " mask: " << maskCount
              << " blend: " << blendCount << std::endl;
#endif

    rebuildTLAS();

    batches_dirty = false;
}

inline AABB transformAABB(
    const AABB& localBounds,
    const glm::mat4& transform
)
{
    AABB result;
    result.reset();

    const glm::vec4& min = localBounds.min;
    const glm::vec4& max = localBounds.max;

    const glm::vec4 corners[8] =
    {
        { min.x, min.y, min.z, 1.0f },
        { max.x, min.y, min.z, 1.0f },
        { min.x, max.y, min.z, 1.0f },
        { max.x, max.y, min.z, 1.0f },

        { min.x, min.y, max.z, 1.0f },
        { max.x, min.y, max.z, 1.0f },
        { min.x, max.y, max.z, 1.0f },
        { max.x, max.y, max.z, 1.0f }
    };

    for (const glm::vec4& corner : corners)
    {
        const glm::vec4 world = transform * corner;

        result.expand(
            glm::vec3(world)
        );
    }

    return result;
}

// TODO: Runs from rebuildSortedBatches() (when batches change) and again
// every frame from Render::updateInstances(). Pick one.
// TODO: `tlas = manager->getTLAS()` copies every node and instance vector on
// each rebuild. Nothing reads this copy; remove the member or share it.
void RenderInstanceManager::rebuildTLAS()
{
    auto* accelerationStructureManager = resourceManager->getAccelerationStructureManager();

    std::vector<TLASBuildInput> inputs;
    inputs.reserve(instances.size());

    for (RenderInstance& instance : instances)
    {
        const glm::mat4& model = instance.getModelMatrix();

        // Shared by every submesh of this instance.
        const glm::mat4 inverseModel = glm::inverse(model);

        for (const BatchRegistration& registration : instance.getRegistrations())
        {
            const RenderBatch* batch = registration.renderBatch;

            if (!batch || !batch->getBLAS())
                continue;

            const Mesh& mesh = *batch->getKey().mesh;

            TLASBuildInput input{};
            input.blas = batch->getBLAS();
            input.bounds = transformAABB(input.blas->getBounds(), model);
            input.inverseTransform = inverseModel;
            input.vertexAddress = mesh.getVertexDeviceAddress();
            input.indexAddress = mesh.getIndexDeviceAddress();
            input.materialIndex = batch->getKey().material;
            input.submeshIndex = batch->getKey().subMeshIndex;
            //TODO userId stays INVALID_USER_ID: the client has no entity ids yet.

            inputs.emplace_back(input);
        }
    }

    accelerationStructureManager->recreateTLAS(
        inputs
    );

    tlas = accelerationStructureManager->getTLAS();
}
// ========================
// BatchKey helpers
// ========================

void RenderInstanceManager::findBatchKey(
    const std::string& meshPath,
    uint32_t subMeshIndex,
    BatchKey& key
)
{
    key.mesh = resourceManager->getMesh(meshPath);
    key.subMeshIndex = subMeshIndex;
    key.material = key.mesh->getSubMeshes()[subMeshIndex].materialIndex;
    key.pipelineFlags =
        GraphicsPipelineManager::PIPE_TOPO_TRIANGLES |
        GraphicsPipelineManager::PIPE_CULL_NONE |
        GraphicsPipelineManager::PIPE_DEPTH_TEST |
        GraphicsPipelineManager::PIPE_DEPTH_WRITE |
        GraphicsPipelineManager::PIPE_BLEND;
}

BatchKey RenderInstanceManager::findBatchKey(
    const std::string& meshPath,
    uint32_t subMeshIndex
)
{
    BatchKey key;
    key.mesh = resourceManager->getMesh(meshPath);
    key.subMeshIndex = subMeshIndex;
    key.material = key.mesh->getSubMeshes()[subMeshIndex].materialIndex;
    key.pipelineFlags =
        GraphicsPipelineManager::PIPE_TOPO_TRIANGLES |
        GraphicsPipelineManager::PIPE_CULL_NONE |
        GraphicsPipelineManager::PIPE_DEPTH_TEST |
        GraphicsPipelineManager::PIPE_DEPTH_WRITE |
        GraphicsPipelineManager::PIPE_BLEND;
    return key;
}

RenderInstanceManager::~RenderInstanceManager()
{
    VkDevice device = resourceManager->getBufferManager()->getDevice();

    batches_map.clear();
    batches_sorted.clear();
    instances.clear();
}