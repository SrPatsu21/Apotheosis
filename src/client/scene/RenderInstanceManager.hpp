#pragma once

#include "../resources/ResourceManager.hpp"
#include "instance/InstanceData.hpp"
#include "instance/RenderInstance.hpp"
#include "../render/RenderBatch.hpp"
#include "../render/GraphicsPipelineManager.hpp"
#include "../raytracing/shader_bvh/AccelerationStructureManager.hpp"
#include "common/accel/config/accelerationStructureConfig.hpp"
#include "../render/BatchKey.hpp"
#include "instance/RenderInstanceRegistration.hpp"

#include <list>

class RenderBatch;

class RenderInstanceManager
{
public:
    struct BatchRanges
    {
        uint32_t opaqueStart = 0;
        uint32_t maskStart = 0;
        uint32_t blendStart = 0;
        uint32_t end = 0;
    };

private:

    std::unordered_map<BatchKey, std::unique_ptr<RenderBatch>, BatchKeyHasher> batches_map;
    std::vector<RenderBatch*> batches_sorted;
    std::vector<RenderInstance> instances;
    AS<DefaultTLASNode, TLASInstance> tlas;
    BatchRanges batchRanges;
    bool batches_dirty = true;

    ResourceManager* resourceManager;

    void addInstance(
        std::shared_ptr<Mesh> mesh,
        RenderInstance* instance
    );

    bool removeInstance(
        RenderInstance* instance
    );

public:
    RenderInstanceRegistration* createRenderInstance(
        std::shared_ptr<Mesh> mesh
    );

    bool removeRenderInstance(
        RenderInstanceRegistration* registration
    );

    void findBatchKey(
        const std::string& meshPath,
        uint32_t subMeshIndex,
        BatchKey& key
    );

    BatchKey findBatchKey(
        const std::string& meshPath,
        uint32_t subMeshIndex
    );

    template<typename Func> void forEachBatch(Func&& func)
    {
        rebuildSortedBatches();

        for (RenderBatch* batch : batches_sorted)
        {
            func(*batch);
        }
    };

    void rebuildSortedBatches();

    // TODO: Runs from rebuildSortedBatches() (when batches change) and again
    // every frame from Render::updateInstances(). Pick one.
    // TODO: `tlas = manager->getTLAS()` copies every node and instance vector on
    // each rebuild. Nothing reads this copy; remove the member or share it.
    void rebuildTLAS();

    std::vector<RenderInstance>& getRenderInstances(){ return instances; };
    RenderInstance* const getRenderInstance(size_t index){ return &instances[index]; };
    const RenderBatch& getBatch(size_t index) const{ return *batches_sorted[index]; };
    const std::vector<RenderBatch*> getBatches() const { return batches_sorted; };
    const BatchRanges& getBatchRanges()const { return batchRanges; };

    RenderInstanceManager(ResourceManager* resourceManager);
    ~RenderInstanceManager();
};