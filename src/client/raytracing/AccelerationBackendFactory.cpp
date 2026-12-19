#include "AccelerationBackendFactory.hpp"

#include <stdexcept>

// This is the only file of the client that needs the BVH widths: the shader BVH
// backend is a template instantiated here with the configured builders.
#include "common/accel/config/accelerationStructureConfig.hpp"
#include "shader_bvh/ShaderBvhBackend.hpp"

std::unique_ptr<IAccelerationBackend> AccelerationBackendFactory::create(
    const Config::ConfigTable& config,
    BufferManager* bufferManager
)
{
    switch (config.rayTracing.backend)
    {
        case Config::RayTracingBackend::ShaderBVH:
            return std::make_unique<
                ShaderBvhBackend<DefaultTLASBuilder, DefaultBLASBuilder>
            >(bufferManager);

        case Config::RayTracingBackend::Hardware:
            // TODO: HardwareRtBackend (5g.4).
            throw std::runtime_error(
                "AccelerationBackendFactory: the hardware backend is not implemented yet"
            );
    }

    throw std::runtime_error("AccelerationBackendFactory: unknown ray tracing backend");
}