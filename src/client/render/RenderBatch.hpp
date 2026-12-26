#pragma once

#include "../scene/RenderInstanceManager.hpp"
#include "../raytracing/IAccelerationBackend.hpp"
#include "../scene/instance/BatchRegistration.hpp"
#include "BatchKey.hpp"
#include <vector>

class RenderBatch {
    friend class RenderInstanceManager;
private:
    BatchKey batchKey;
    std::vector<InstanceData> instancesData;
    std::vector<BatchRegistration*> batchRegistrations;
    BLASHandle blas = INVALID_BLAS;
public:
    explicit RenderBatch(
        BatchKey batchKey
    );

    ~RenderBatch();

    RenderBatch(const RenderBatch& other) = delete;
    RenderBatch& operator=(const RenderBatch& other) = delete;

    RenderBatch(RenderBatch&& other) noexcept;
    RenderBatch& operator=(RenderBatch&& other) noexcept;

    void addInstance(
        RenderInstance* instance
    );

    void removeInstance(
        RenderInstance* instance,
        size_t intregistrationsIndex
    );

    bool empty();


    const BatchKey& getKey() const { return batchKey; }
    std::vector<BatchRegistration*> getRenderInstance() const{ return batchRegistrations; }
    const std::vector<InstanceData>& getInstancesData() const { return instancesData; }
    InstanceData& getInstanceData(size_t index) { return instancesData[index]; }

    void setBLAS(BLASHandle handle) { blas = handle; }
    BLASHandle getBLAS() const { return blas; }
};