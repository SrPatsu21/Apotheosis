#pragma once

#include <cstdint>

namespace Config
{
    enum class LightType : uint32_t
    {
        Point = 0U,
        Area = 1U
    };

    // How rays are traced. Only meaningful when LightingBits::RayTracing is set.
    enum class RayTracingBackend : uint32_t
    {
        // BVH built on the CPU and traversed in the fragment shader.
        // Needs nothing beyond Vulkan 1.2.
        ShaderBVH = 0U,

        // Native acceleration structures and ray queries
        // (VK_KHR_acceleration_structure + VK_KHR_ray_query).
        Hardware = 1U
    };

    // How the swapchain presents. FIFO is used when the driver lacks the request.
    enum class PresentMode : uint32_t
    {
        Fifo = 0,
        Mailbox = 1,
        Immediate = 2
    };

    enum RenderBits : uint64_t
    {
        // Geometry / Deferred
        UseGbuffer = 1ull << 0,

        // Optional geometry features
        UseGeometryShader = 1ull << 1
    };


    enum LightingBits : uint64_t
    {
        Shadows = 1ull << 0,
        SSAO    = 1ull << 1,

        // Shadows are traced with rays; RayTracingConfig::backend says how.
        RayTracing = 1ull << 2
    };


    enum PostBits : uint64_t
    {
        Bloom   = 1ull << 0,
        Tonemap = 1ull << 1,
        TAA     = 1ull << 2
    };


    struct RenderConfig
    {
        uint64_t flags = 0;

        // Requested swapchain present mode. The display paces the frame in
        // Fifo and Mailbox. Immediate does not.
        PresentMode presentMode = PresentMode::Mailbox;

        // CPU frame cap. 0 leaves pacing to the present mode.
        uint32_t maxFPS = 0;

        // Geometry color and depth samples: 1, 2, 4, 8, 16, 32 or 64.
        // 1 disables MSAA. The device may provide fewer. The samples stay
        // in the GBuffer.
        uint32_t geometrySamples = 4;

        bool has(RenderBits bit) const
        {
            return (flags & uint64_t(bit)) != 0;
        }
    };


    struct LightingConfig
    {
        LightType type = LightType::Point;

        uint64_t flags = 0;

        // Lighting-pass samples: 1, 2, 4, 8, 16, 32 or 64.
        // 1 traces one shadow ray on each traced pixel. Above 1, every
        // sample traces its own ray. The device may provide fewer.
        uint32_t lightSamples = 1;

        // Screen pixels on each side of one lighting texel. 1 renders
        // the lighting image at the screen size. 2 renders one texel
        // for every 2x2 screen pixels, about a quarter of the threads.
        // Independent of both sample counts.
        uint32_t shadowStride = 9;

        bool has(LightingBits bit) const
        {
            return (flags & uint64_t(bit)) != 0;
        }
    };


    struct PostConfig
    {
        uint64_t flags = 0;

        bool has(PostBits bit) const
        {
            return (flags & uint64_t(bit)) != 0;
        }
    };


    struct ResourceConfig
    {
        // Reserved when the managers are created. Set these before that
        // (later, from a count of the scene) to size the tables exactly.
        uint32_t maxTextures = 1024;
        uint32_t maxMaterials = 1024;
        uint32_t maxInstances = 21080;
        uint32_t maxLightInstances = 32;
    };


    struct RayTracingConfig
    {
        // Set by the engine after the driver is identified (see
        // Render::configureRayTracing); the managers and the pipelines read it.
        RayTracingBackend backend = RayTracingBackend::ShaderBVH;

        // Asks the selector to use the hardware path when the driver has it.
        // Set to false to force the shader BVH (to compare the two).
        bool preferHardware = false;
    };


    class ConfigTable
    {
    public:

        RenderConfig render;
        LightingConfig lighting;
        PostConfig post;
        ResourceConfig resources;
        RayTracingConfig rayTracing;

    public:

        static constexpr uint64_t Bit(RenderBits bit)
        {
            return uint64_t(bit);
        }

        static constexpr uint64_t Bit(LightingBits bit)
        {
            return uint64_t(bit);
        }

        static constexpr uint64_t Bit(PostBits bit)
        {
            return uint64_t(bit);
        }
    };
}