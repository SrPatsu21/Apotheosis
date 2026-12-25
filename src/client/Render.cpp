#include "Render.hpp"
#include "render/pipelines/IPipelineProvider.hpp"
#include "render/render_pass/GeometryGBufferRenderPassProvider.hpp"
#include "render/render_pass/TransparentGBufferRenderPassProvider.hpp"
#include "render/render_pass/DeferredLightingRenderPassProvider.hpp"
#include "render/render_pass/CompositeRenderPassProvider.hpp"
#include "render/frame_buffer/GBufferFramebufferProvider.hpp"
#include "render/frame_buffer/DeferredLightingFramebufferProvider.hpp"
#include "render/frame_buffer/CompositeFramebufferProvider.hpp"
#include "raytracing/RayTracingSelector.hpp"

#include <chrono>
#include <iostream>

namespace
{
    VkPresentModeKHR toVulkanPresentMode(Config::PresentMode mode)
    {
        switch (mode)
        {
            case Config::PresentMode::Mailbox:
                return VK_PRESENT_MODE_MAILBOX_KHR;
            case Config::PresentMode::Immediate:
                return VK_PRESENT_MODE_IMMEDIATE_KHR;
            case Config::PresentMode::Fifo:
                return VK_PRESENT_MODE_FIFO_KHR;
        }

        return VK_PRESENT_MODE_FIFO_KHR;
    }

    VkSampleCountFlagBits sampleCountFromConfig(uint32_t samples)
    {
        if (samples >= 64)
            return VK_SAMPLE_COUNT_64_BIT;
        if (samples >= 32)
            return VK_SAMPLE_COUNT_32_BIT;
        if (samples >= 16)
            return VK_SAMPLE_COUNT_16_BIT;
        if (samples >= 8)
            return VK_SAMPLE_COUNT_8_BIT;
        if (samples >= 4)
            return VK_SAMPLE_COUNT_4_BIT;
        if (samples >= 2)
            return VK_SAMPLE_COUNT_2_BIT;
        return VK_SAMPLE_COUNT_1_BIT;
    }
}

VkSampleCountFlagBits Render::geometrySampleCount() const
{
    return coreVulkan->findMaxLimitedUsableSampleCount(
        sampleCountFromConfig(config.render.geometrySamples),
        coreVulkan->getPhysicalDevice()
    );
}

VkSampleCountFlagBits Render::lightSampleCount() const
{
    VkSampleCountFlagBits samples = coreVulkan->findMaxLimitedUsableSampleCount(
        sampleCountFromConfig(config.lighting.lightSamples),
        coreVulkan->getPhysicalDevice()
    );

    if (samples == VK_SAMPLE_COUNT_1_BIT)
        return samples;

    // Per-sample shadow rays need sample-rate shading.
    VkPhysicalDeviceFeatures features{};
    vkGetPhysicalDeviceFeatures(
        coreVulkan->getPhysicalDevice(),
        &features
    );

    if (!features.sampleRateShading)
        return VK_SAMPLE_COUNT_1_BIT;

    return samples;
}

Render::Render(){

    config.lighting.flags =
        Config::ConfigTable::Bit(Config::LightingBits::Shadows) |
        Config::ConfigTable::Bit(Config::LightingBits::RayTracing);
};

int Render::run(){
    //GLFW things
    initWindow();
    // Basic all vulkan setup
    initVulkan();
    // The 3D objects
    #ifndef NDEBUG
        // g_actualCommandBuffer = commandManager->getCommandBuffers()[currentFrame];
        // initVulkanDebugMarkers(coreVulkan->getDevice());
    #endif

    initInstances();

    // 0 leaves pacing to the swapchain present mode (config.render.presentMode).
    const uint32_t maxFPS = config.render.maxFPS;
    const double targetFrameTime = maxFPS > 0 ? 1.0 / static_cast<double>(maxFPS) : 0.0;

    double lastFrameTime = glfwGetTime();
    double nextFrameTime = lastFrameTime;

    double fpsTimer = lastFrameTime;

    int frameCount = 0;
    double fps = 0.0;

    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();

        #ifndef NDEBUG
            // g_actualCommandBuffer = commandManager->getCommandBuffers()[currentFrame];
        #endif

        if (targetFrameTime > 0.0) {
            while (true) {
                double now = glfwGetTime();
                double remaining = nextFrameTime - now;

                if (remaining <= 0.0)
                    break;

                if (remaining > 0.001) {
                    std::this_thread::sleep_for(
                        std::chrono::microseconds(
                            static_cast<long long>((remaining - 0.0005) * 1'000'000.0)
                        )
                    );
                } else {
                    std::this_thread::yield();
                }
            }
        }

        double currentTime = glfwGetTime();
        double elapsed = currentTime - lastFrameTime;
        lastFrameTime = currentTime;

        if (targetFrameTime > 0.0) {
            nextFrameTime += targetFrameTime;

            if (currentTime > nextFrameTime + targetFrameTime) {
                nextFrameTime = currentTime + targetFrameTime;
            }
        }

        updateInstances(
            currentTime,
            elapsed
        );

        drawFrame();

        frameCount++;

        if (currentTime - fpsTimer >= 1.0) {
            fps = frameCount / (currentTime - fpsTimer);

            std::cout
                << "time: " << currentTime
                << " | Delta: " << elapsed << " s"
                << " | FPS: " << fps
                << std::endl;

            frameCount = 0;
            fpsTimer = currentTime;
        }
    }

    cleanup();
    return 0;
}


void Render::initWindow(){
    if (!glfwInit()) {
        throw std::runtime_error("Failed to init GLFW");
    }

    // no OpenGL
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    // block resize
    glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);
    // screen config
    this->window = glfwCreateWindow(this->width, this->height, "Apotheosis", nullptr, nullptr);
    glfwSetWindowUserPointer(this->window, this);
    glfwSetFramebufferSizeCallback(this->window, framebufferResizeCallback);
};

void Render::initVulkan(){
    //* Core Vulkan
    createCoreVulkan();

    configureRayTracing();

    // Create swapchain
    createSwapchain();

    // Create render pass
    createRenderPasses();

    // Create camera buffer, sampler e default textures
    createCameraAndSamplers();

    // Create framebuffers / gBuffer / gBufferDescriptorManager
    createSwapchainDependentResources();

    // Create sync objects + command manager
    createCommandAndSyncObjects();

    // Create descriptor managers
    createDescriptorManagers();

    // Create graphics pipeline
    createGraphicsPipelineObjects();

    #ifndef NDEBUG
        VkPhysicalDeviceProperties deviceProperties;
        vkGetPhysicalDeviceProperties(
            coreVulkan->getPhysicalDevice(),
            &deviceProperties
        );

        std::cout << "Push Constant Max Size: " << deviceProperties.limits.maxPushConstantsSize << " bytes\n";
    #endif

    vkDeviceWaitIdle(coreVulkan->getDevice());
};

void Render::createCoreVulkan(){
    coreVulkan = new CoreVulkan(
        window,
        {},
        {},
        {},
        {}
    );

    bufferManager = new BufferManager(
        coreVulkan->getPhysicalDevice(),
        coreVulkan->getDevice(),
        coreVulkan->getGraphicsQueue(),
        coreVulkan->getGraphicsQueueFamilyIndices().graphicsFamily.value()
    );
}

void Render::configureRayTracing()
{
    const bool hardware = coreVulkan->isHardwareRayTracingEnabled();

    config.rayTracing.backend = RayTracingSelector::select(config, *coreVulkan);

    #ifndef NDEBUG
        std::cout << "Hardware ray query: "
                << (hardware ? "available" : "not available")
                << " | ray tracing backend: ShaderBVH" << std::endl;
    #endif
}

void Render::createSwapchain(){
    swapchainManager = new SwapchainManager(
        coreVulkan->getDevice(),
        coreVulkan->getGraphicsQueueFamilyIndices(),
        coreVulkan->getSwapchainSupportDetails(),
        coreVulkan->getSurface(),
        window,
        toVulkanPresentMode(config.render.presentMode),
        {}
    );
}

void Render::createCameraAndSamplers(){
    // Create camera buff with uniformBuffer
    cameraBufferManager = new CameraBufferManager(
        coreVulkan->getDevice(),
        bufferManager,
        Render::MAX_FRAMES_IN_FLIGHT,
        window
    );

    //MultiSampling implementation
    samplerManagerForStaticTextures = new SamplerManager(
        coreVulkan->getPhysicalDevice(),
        coreVulkan->getDevice()
    );
}

void Render::createDescriptorManagers(){

    resourceManager = new ResourceManager(
        coreVulkan->getPhysicalDevice(),
        coreVulkan->getDevice(),
        bufferManager,
        config
    );

    auto accelerationStructureManager = resourceManager->getAccelerationBackend();
    globalDescriptorManager = new GlobalDescriptorManager(
        coreVulkan->getDevice(),
        this->cameraBufferManager,
        accelerationStructureManager,
        Render::MAX_FRAMES_IN_FLIGHT
    );

    instanceDescriptorManager = new InstanceDescriptorManager(
        coreVulkan->getDevice(),
        bufferManager,
        coreVulkan->getAtomSize(),
        Render::MAX_FRAMES_IN_FLIGHT,
        config.resources.maxInstances
    );
    particleInstanceDescriptorManager = new ParticleInstanceDescriptorManager(
        coreVulkan->getDevice(),
        bufferManager,
        coreVulkan->getAtomSize(),
        Render::MAX_FRAMES_IN_FLIGHT,
        config.resources.maxInstances
    );
    lightInstanceManager = new LightInstanceManager(
        coreVulkan->getDevice(),
        bufferManager,
        coreVulkan->getAtomSize(),
        Render::MAX_FRAMES_IN_FLIGHT,
        config.resources.maxLightInstances
    );
}

void Render::createCommandAndSyncObjects(){
    // create semaphore and fence
    createSyncObjects();
    initImagesInFlight(
        this->swapchainManager->getImages().size()
    );

    // Create command
    commandManager = new CommandManager(
        coreVulkan->getDevice(),
        coreVulkan->getGraphicsQueueFamilyIndices().graphicsFamily.value(),
        this->gBufferFramebufferManager->getFramebuffers(),
        this->swapchainManager->getImages().size(),
        4
    );
}

void Render::createRenderPasses(){
    RenderPassManager::Description description1, description2, description3;

    const VkSampleCountFlagBits geometrySamples = geometrySampleCount();
    const VkSampleCountFlagBits lightSamples = lightSampleCount();

    #ifndef NDEBUG
        uint32_t shadowStride = config.lighting.shadowStride;
        if (shadowStride < 1u)
            shadowStride = 1u;

        std::cout
            << "Geometry samples: " << static_cast<uint32_t>(geometrySamples)
            << " | light samples: " << static_cast<uint32_t>(lightSamples)
            << " | shadow stride: " << shadowStride
            << std::endl;
    #endif

    GeometryGBufferRenderPassProvider::build(
        description1,
        geometrySamples,
        coreVulkan->getDepthFormat()
    );
    gBufferRenderPassManager = new RenderPassManager(
        coreVulkan->getDevice(),
        std::move(description1)
    );

    TransparentGBufferRenderPassProvider::build(
        description2,
        geometrySamples,
        coreVulkan->getDepthFormat()
    );
    transparentRenderPassManager = new RenderPassManager(
        coreVulkan->getDevice(),
        std::move(description2)
    );

    DeferredLightingRenderPassProvider::build(
        description3,
        lightSamples
    );
    deferredLightRenderPassManager = new RenderPassManager(
        coreVulkan->getDevice(),
        std::move(description3)
    );

    RenderPassManager::Description compositeDescription;
    CompositeRenderPassProvider::build(
        compositeDescription,
        swapchainManager->getImageFormat()
    );
    compositeRenderPassManager = new RenderPassManager(
        coreVulkan->getDevice(),
        std::move(compositeDescription)
    );
}

void Render::createSwapchainDependentResources(){
    std::vector<std::vector<VkImageView>> attachmentsVector;

    // ==========================
    // GBuffer
    // ==========================
    gBuffer = new GBuffer;
    const VkSampleCountFlagBits geometrySamples = geometrySampleCount();

    gBuffer->create(
        coreVulkan->getDevice(),
        coreVulkan->getPhysicalDevice(),
        swapchainManager->getExtent(),
        coreVulkan->getDepthFormat(),
        geometrySamples
    );

    gBufferDescriptorManager = new GBufferDescriptorManager(
        coreVulkan->getDevice(),
        gBuffer
    );

    GBufferFramebufferProvider::GBufferAttachments gBufferAttachments{
        .position = gBuffer->getView(GBuffer::Attachment::Position),
        .albedo = gBuffer->getView(GBuffer::Attachment::Albedo),
        .normal = gBuffer->getView(GBuffer::Attachment::Normal),
        .material = gBuffer->getView(GBuffer::Attachment::Material),
        .depth = gBuffer->getView(GBuffer::Attachment::Depth)
    };

    GBufferFramebufferProvider::build(
        gBufferAttachments,
        swapchainManager->getImageViews().size(),
        attachmentsVector
    );

    gBufferFramebufferManager = new FramebufferManager(
        coreVulkan->getDevice(),
        gBufferRenderPassManager->get(),
        swapchainManager->getImageViews().size(),
        swapchainManager->getExtent(),
        attachmentsVector
    );

    // ==========================
    // Transparent GBuffer
    // ==========================
    attachmentsVector.clear();
    transparentGBuffer = new TransparentGBuffer;
    transparentGBuffer->create(
        coreVulkan->getDevice(),
        coreVulkan->getPhysicalDevice(),
        swapchainManager->getExtent(),
        geometrySamples
    );

    transparentGBufferDescriptorManager = new TransparentGBufferDescriptorManager(
        coreVulkan->getDevice(),
        transparentGBuffer
    );

    GBufferFramebufferProvider::GBufferAttachments transparentGBufferAttachments{
        .position = transparentGBuffer->getView(TransparentGBuffer::Attachment::Position),
        .albedo = transparentGBuffer->getView(TransparentGBuffer::Attachment::Albedo),
        .normal = transparentGBuffer->getView(TransparentGBuffer::Attachment::Normal),
        .material = transparentGBuffer->getView(TransparentGBuffer::Attachment::Material),
        .depth = gBuffer->getView(GBuffer::Attachment::Depth)
    };
    GBufferFramebufferProvider::build(
        transparentGBufferAttachments,
        swapchainManager->getImageViews().size(),
        attachmentsVector
    );

    transparentFramebufferManager = new FramebufferManager(
        coreVulkan->getDevice(),
        transparentRenderPassManager->get(),
        swapchainManager->getImageViews().size(),
        swapchainManager->getExtent(),
        attachmentsVector
    );

    // ==========================
    // Lighting
    // ==========================
    deferredLightingBuffer = new DeferredLightingBuffer;

    const VkExtent2D lightExtent = lightingImageExtent(
        swapchainManager->getExtent(),
        config.lighting.shadowStride
    );

    #ifndef NDEBUG
        std::cout
            << "Lighting image: " << lightExtent.width
            << "x" << lightExtent.height
            << std::endl;
    #endif

    deferredLightingBuffer->create(
        coreVulkan->getDevice(),
        coreVulkan->getPhysicalDevice(),
        lightExtent,
        lightSampleCount()
    );

    deferredLightingDescriptorManager =
        new DeferredLightingDescriptorManager(
            coreVulkan->getDevice(),
            deferredLightingBuffer
        );

    attachmentsVector.clear();

    DeferredLightingFramebufferProvider::build(
        deferredLightingBuffer->getView(),
        deferredLightingBuffer->getTransparentView(),
        swapchainManager->getImageViews().size(),
        attachmentsVector
    );

    deferredLightingFramebufferManager =
        new FramebufferManager(
            coreVulkan->getDevice(),
            deferredLightRenderPassManager->get(),
            swapchainManager->getImageViews().size(),
            lightExtent,
            attachmentsVector
        );

    // ==========================
    // Composite
    // ==========================
    attachmentsVector.clear();
    CompositeFramebufferProvider::build(
        swapchainManager->getImageViews(),
        swapchainManager->getImageViews().size(),
        attachmentsVector
    );

    compositeFramebufferManager = new FramebufferManager(
        coreVulkan->getDevice(),
        compositeRenderPassManager->get(),
        swapchainManager->getImageViews().size(),
        swapchainManager->getExtent(),
        attachmentsVector
    );
}

void Render::createGraphicsPipelineObjects(){
    PipelineCreationContext pipelineContext{
        .device = coreVulkan->getDevice(),
        .gBufferRenderPass = gBufferRenderPassManager->get(),
        .msaa = VK_SAMPLE_COUNT_1_BIT,
        .geometrySamples = geometrySampleCount(),
        .lightSamples = lightSampleCount(),
        .supportedFeatures12 = coreVulkan->getSupportedFeatures12(),
        .config = &config
    };
    pipelineContext.globalLayout = globalDescriptorManager->getLayout();
    pipelineContext.materialLayout = resourceManager->getMaterialManager()->getDescriptorSetLayout();
    pipelineContext.instanceLayout = instanceDescriptorManager->getLayout();
    pipelineContext.particleLayout = particleInstanceDescriptorManager->getLayout();

    pipelineContext.lightRenderPass = deferredLightRenderPassManager->get();
    pipelineContext.compositeRenderPass = compositeRenderPassManager->get();

    pipelineContext.gBufferLayout = gBufferDescriptorManager->getLayout();
    pipelineContext.transparentGBufferLayout = transparentGBufferDescriptorManager->getLayout();
    pipelineContext.lightingLayout = lightInstanceManager->getLightDescriptorManager()->getDescriptorSetLayout();
    pipelineContext.deferredLightingLayout = deferredLightingDescriptorManager->getLayout();

    // Create graphics pipeline
    graphicsPipeline = new GraphicsPipelineManager(
        coreVulkan->getDevice(),
        swapchainManager->getExtent(),
        pipelineContext,
        config
    );
}

void Render::initInstances() {

    renderInstanceManager = new RenderInstanceManager(resourceManager);

    // ------------------------------------------------------------------
    // Constants
    // ------------------------------------------------------------------
    constexpr float TWO_PI = 6.28318530718f;

    // Tweak these to match the real size of each model.
    constexpr float MAXWELL_SCALE  = 0.2f;
    constexpr float CROWN_SCALE    = 1.0f;
    constexpr float THRESHER_SCALE = 1.0f;

    // ------------------------------------------------------------------
    // Meshes (fetched once, reused by every instance)
    // ------------------------------------------------------------------
    auto floorMesh    = resourceManager->getMesh("default/1.0.0_m1/floor");
    auto maxwellMesh  = resourceManager->getMesh("default/1.0.0_m1/maxwell");
    auto globeMesh    = resourceManager->getMesh("default/1.0.0_m1/glass_globe");
    auto paneMesh     = resourceManager->getMesh("default/1.0.0_m1/glass_pane");

    // ------------------------------------------------------------------
    // Helper: creates an instance, places it and updates its model matrix.
    // The registration is not stored; instances can be retrieved later by
    // iterating the manager's vector.
    // ------------------------------------------------------------------
    auto spawn = [this](auto mesh, const glm::vec3& position, const glm::vec3& scale) {
        RenderInstanceRegistration* registration =
            renderInstanceManager->createRenderInstance(mesh);

        RenderInstance* instance =
            renderInstanceManager->getRenderInstance(registration->indexInVector);

        instance->scale = scale;
        instance->position += position;
        instance->updateModelMatrix();
    };

    // ------------------------------------------------------------------
    // Base scene (original instances)
    // ------------------------------------------------------------------
    spawn(floorMesh,   {0.0f, -5.0f,  0.0f}, glm::vec3(100.0f));  // main floor
    spawn(floorMesh,   {0.0f, 4.0f,  0.0f}, glm::vec3(0.2f));    // small floating floor
    spawn(maxwellMesh, {0.0f, 1.0f,  0.0f}, glm::vec3(0.2f));
    spawn(maxwellMesh, {2.0f, 5.0f,  0.0f}, glm::vec3(0.2f));
    spawn(globeMesh,   {0.0f, 3.0f,  2.0f}, glm::vec3(2.0f));
    spawn(paneMesh,    {0.0f, 3.0f, -4.0f}, glm::vec3(0.5f));
    spawn(paneMesh,    {0.0f, 6.0f, -4.0f}, glm::vec3(0.5f));

    // ------------------------------------------------------------------
    // BVH stress test (fully deterministic, no randomness)
    // Each pattern produces a different spatial distribution for the TLAS.
    // ------------------------------------------------------------------

    // 1) Maxwell grid: 6x6, spacing 6. Scale cycles over 4 values so
    //    neighbouring AABBs have different sizes.
    {
        constexpr int   COUNT   = 6;
        constexpr float SPACING = 6.0f;
        const glm::vec3 origin(-15.0f, 0.0f, 5.0f);

        for (int x = 0; x < COUNT; ++x) {
            for (int z = 0; z < COUNT; ++z) {
                const int   i = x * COUNT + z;
                const float s = MAXWELL_SCALE * (1.0f + 0.5f * float(i % 4));
                spawn(
                    maxwellMesh,
                    origin + glm::vec3(x * SPACING, 0.0f, z * SPACING),
                    glm::vec3(s)
                );
            }
        }
    }

    // 3x3x3 dense cluster: heavy AABB overlap, a harsh case for BVH splits.
    {
        constexpr int   COUNT   = 3;
        constexpr float SPACING = 0.8f;
        const glm::vec3 origin(30.0f, 1.0f, 10.0f);

        for (int x = 0; x < COUNT; ++x)
            for (int y = 0; y < COUNT; ++y)
                for (int z = 0; z < COUNT; ++z)
                    spawn(
                        maxwellMesh,
                        origin + glm::vec3(x, y, z) * SPACING,
                        glm::vec3(0.1f)
                    );
    }

    // 5) Glass pane column: long thin AABBs stacked vertically.
    for (int i = 0; i < 8; ++i) {
        spawn(paneMesh, {-30.0f, 2.0f + float(i) * 3.0f, 0.0f}, glm::vec3(0.5f));
    }

    // 6) Glass globe line along X, growing in size.
    for (int i = 0; i < 5; ++i) {
        spawn(globeMesh, {-20.0f + float(i) * 8.0f, 3.0f, 40.0f}, glm::vec3(1.0f + 0.5f * float(i)));
    }

    // ------------------------------------------------------------------
    // Lights
    // ------------------------------------------------------------------
    lightInstanceManager->createLight({
        .position  = glm::vec3(0.0f, 100.0f, 0.0f),
        .intensity = 20000.0f,
        .color     = glm::vec3(1.0f),
        .radius    = 10.0f,
        .type      = Config::LightType::Point,
        .range     = 1000.0f,
        ._pad0     = 0.0f,
        ._pad1     = 0.0f
    });
}

void Render::updateInstances(
    double time,
    double deltaTime
){
    // The per-frame buffers written below (camera, instances, TLAS) may still be in use by the GPU.
    vkWaitForFences(coreVulkan->getDevice(), 1, &inFlightFences[currentFrame], VK_TRUE, UINT64_MAX);

    // Update UBOs for this frame
    {
        cameraBufferManager->updateCamera(
            currentFrame,
            static_cast<float>(deltaTime),
            swapchainManager->getExtent()
        );
    }

    // Update render instances
    {
        std::vector<RenderInstance>& renderInstances = renderInstanceManager->getRenderInstances();
        const std::size_t renderInstancesSize = renderInstances.size();

        // Lazily capture the base positions (instances are created in initInstances).
        if (instanceBasePositions.size() != renderInstancesSize) {
            instanceBasePositions.resize(renderInstancesSize);
            for (std::size_t i = 0; i < renderInstancesSize; i++) {
                instanceBasePositions[i] = renderInstances[i].position;
            }
        }

        const float t = static_cast<float>(time);

        // Index 0 is the floor and never moves.
        for (std::size_t i = 1; i < renderInstancesSize; i++)
        {
            // Deterministic per-instance parameters derived only from the index.
            const float phase     = float(i) * 0.5f;
            const float amplitude = 2.0f + float(i % 5);          // 2..6 units
            const float speed     = 0.4f + 0.1f * float(i % 4);   // 0.4..0.7 rad/s

            glm::vec3 offset(0.0f);

            switch (i % 5) {
                case 0: // slide along X
                    offset.x = std::sin(t * speed + phase) * amplitude;
                    break;
                case 1: // slide along Z
                    offset.z = std::sin(t * speed + phase) * amplitude;
                    break;
                case 2: // bob up and down (never goes below the base height)
                    offset.y = (0.5f + 0.5f * std::sin(t * speed + phase)) * amplitude;
                    break;
                case 3: // orbit around the base position on the XZ plane
                    offset.x = std::cos(t * speed + phase) * amplitude;
                    offset.z = std::sin(t * speed + phase) * amplitude;
                    break;
                default: // static: keeps part of the TLAS unchanged between frames
                    break;
            }

            renderInstances[i].position = instanceBasePositions[i] + offset;
            renderInstances[i].updateModelMatrix();
        }

        uint32_t currentOffset = 0;
        renderInstanceManager->forEachBatch(
            [&](RenderBatch& batch)
            {
                instanceDescriptorManager->update(
                    currentFrame,
                    currentOffset,
                    batch.getInstancesData()
                );
                currentOffset += static_cast<uint32_t>(batch.getInstancesData().size());
            }
        );
    }

    // Lights
    this->lightInstanceManager->update(currentFrame);

    // TLAS
    renderInstanceManager->rebuildTLAS(currentFrame);
}

void Render::drawFrame(){
    // Wait for this frame to be free
    vkWaitForFences(coreVulkan->getDevice(), 1, &this->inFlightFences[this->currentFrame], VK_TRUE, UINT64_MAX);

    uint32_t imageIndex;
    VkResult next_img_result = vkAcquireNextImageKHR(
        coreVulkan->getDevice(),
        this->swapchainManager->getSwapchain(),
        UINT64_MAX,
        this->imageAvailableSemaphores[this->currentFrame],
        VK_NULL_HANDLE,
        &imageIndex
    );

    if (next_img_result == VK_ERROR_OUT_OF_DATE_KHR) {
        recreateSwapChain();
        return;
    } else if (next_img_result != VK_SUCCESS && next_img_result != VK_SUBOPTIMAL_KHR) {
        throw std::runtime_error("failed to acquire swap chain image!");
    }

    // If this swapchain image is already in flight, wait for the fence that owns it
    if (this->imagesInFlight[imageIndex] != VK_NULL_HANDLE) {
        vkWaitForFences(coreVulkan->getDevice(), 1, &this->imagesInFlight[imageIndex], VK_TRUE, UINT64_MAX);
    }
    // Mark this image as now owned by the current frame's fence
    this->imagesInFlight[imageIndex] = this->inFlightFences[this->currentFrame];

    // Reset the fence for the current frame
    vkResetFences(coreVulkan->getDevice(), 1, &this->inFlightFences[this->currentFrame]);

    // Reset + record only the command buffer for this swapchain image
    VkCommandBuffer cmd = this->commandManager->getCommandBuffers()[imageIndex];

    vkResetCommandBuffer(cmd, 0);
    std::vector<VkFramebuffer> auxVkFramebuffers = {};

    this->commandManager->recordCommandBuffer(
        imageIndex,
        currentFrame,
        gBufferRenderPassManager->get(),
        transparentRenderPassManager->get(),
        deferredLightRenderPassManager->get(),
        compositeRenderPassManager->get(),
        graphicsPipeline,
        gBufferFramebufferManager->getFramebuffers(),
        transparentFramebufferManager->getFramebuffers(),
        deferredLightingFramebufferManager->getFramebuffers(),
        compositeFramebufferManager->getFramebuffers(),
        swapchainManager->getExtent(),
        globalDescriptorManager,
        instanceDescriptorManager,
        particleInstanceDescriptorManager,
        renderInstanceManager,
        gBufferDescriptorManager,
        transparentGBufferDescriptorManager,
        resourceManager->getMaterialManager(),
        lightInstanceManager,
        resourceManager->getAccelerationBackend(),
        deferredLightingDescriptorManager,
        particlesData,
        {},
        {},
        {},
        {},
        config
    );

    // --- Submit work ---
    VkSemaphore waitSemaphores[] = { this->imageAvailableSemaphores[this->currentFrame] };
    VkPipelineStageFlags waitStages[] = { VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT };
    VkSemaphore signalSemaphores[] = { this->renderFinishedSemaphores[imageIndex] };

    VkSubmitInfo submitInfo{};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submitInfo.waitSemaphoreCount = 1;
    submitInfo.pWaitSemaphores = waitSemaphores;
    submitInfo.pWaitDstStageMask = waitStages;
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &cmd;
    submitInfo.signalSemaphoreCount = 1;
    submitInfo.pSignalSemaphores = signalSemaphores;

    if (vkQueueSubmit(coreVulkan->getGraphicsQueue(), 1, &submitInfo, this->inFlightFences[this->currentFrame]) != VK_SUCCESS) {
        throw std::runtime_error("failed to submit draw command buffer!");
    }

    // Present image
    VkPresentInfoKHR presentInfo{};
    presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    presentInfo.waitSemaphoreCount = 1;
    presentInfo.pWaitSemaphores = signalSemaphores;
    VkSwapchainKHR swapChains[] = { this->swapchainManager->getSwapchain() };
    presentInfo.swapchainCount = 1;
    presentInfo.pSwapchains = swapChains;
    presentInfo.pImageIndices = &imageIndex;
    presentInfo.pResults = nullptr;

    VkResult presentResult = vkQueuePresentKHR(coreVulkan->getPresentQueue(), &presentInfo);
    if (presentResult == VK_ERROR_OUT_OF_DATE_KHR || presentResult == VK_SUBOPTIMAL_KHR  || framebufferResized) {
        framebufferResized = false;
        recreateSwapChain();
    } else if (presentResult != VK_SUCCESS) {
        throw std::runtime_error("failed to present swap chain image!");
    }

    // Advance to next frame slot
    this->currentFrame = (this->currentFrame + 1) % Render::MAX_FRAMES_IN_FLIGHT;
}

void Render::cleanup(){
    if (coreVulkan)
    {
        // 1) Stop the GPU first so nothing is in flight.
        if (coreVulkan->getDevice() != VK_NULL_HANDLE) {
            vkQueueWaitIdle(coreVulkan->getPresentQueue());
            vkDeviceWaitIdle(coreVulkan->getDevice());
        }

        // 2) Per-frame sync primitives.
        for (VkSemaphore s : this->renderFinishedSemaphores)
            if (s != VK_NULL_HANDLE) vkDestroySemaphore(coreVulkan->getDevice(), s, nullptr);
        this->renderFinishedSemaphores.clear(); this->renderFinishedSemaphores.shrink_to_fit();

        for (VkSemaphore s : this->imageAvailableSemaphores)
            if (s != VK_NULL_HANDLE) vkDestroySemaphore(coreVulkan->getDevice(), s, nullptr);
        this->imageAvailableSemaphores.clear(); this->imageAvailableSemaphores.shrink_to_fit();

        for (VkFence f : this->inFlightFences)
            if (f != VK_NULL_HANDLE) vkDestroyFence(coreVulkan->getDevice(), f, nullptr);
        this->inFlightFences.clear(); this->inFlightFences.shrink_to_fit();

        // 3) Managers: destroy in strict reverse-creation order.
        if (renderInstanceManager){ delete renderInstanceManager; renderInstanceManager = nullptr; }
        if (lightInstanceManager){ delete lightInstanceManager; lightInstanceManager = nullptr; }

        if (samplerManagerForStaticTextures) { delete samplerManagerForStaticTextures; samplerManagerForStaticTextures = nullptr; }
        if ( resourceManager ){ delete resourceManager; resourceManager = nullptr; }
        if (this->commandManager){ delete this->commandManager; this->commandManager = nullptr; }

        // 4) Swapchain Dependents
        destroySwapchainDependentResources();

        // 5) Not Swapchain Dependents
        if (globalDescriptorManager){ delete globalDescriptorManager; globalDescriptorManager = nullptr; }
        if (instanceDescriptorManager){ delete instanceDescriptorManager; instanceDescriptorManager = nullptr; }
        if (particleInstanceDescriptorManager){ delete particleInstanceDescriptorManager; particleInstanceDescriptorManager = nullptr; }
        if (this->cameraBufferManager){ delete this->cameraBufferManager; this->cameraBufferManager = nullptr; }
        if ( bufferManager ){ delete bufferManager; bufferManager = nullptr; }

        // Swapchain and resources that own VkSwapchainKHR should be last among managers.
        if (this->swapchainManager)
        {
            delete this->swapchainManager;
            this->swapchainManager = nullptr;
        }

        // 6) Vulkan core teardown (device, surface, instance, debug messenger, etc.).
        //    Ensure CoreVulkan::destroy() destroys in the order:
        //    - vkDeviceWaitIdle (if not already) -> vkDestroyDevice
        //    - vkDestroySurfaceKHR
        //    - vkDestroyInstance
        //    - Destroy debug messenger (if you use one) before vkDestroyInstance.
        if (this->coreVulkan) {
            delete coreVulkan;
            this->coreVulkan = nullptr;
        }
    }

    // 7) Windowing. Destroy the window AFTER you've destroyed the VkSurfaceKHR.
    if (this->window) {
        glfwDestroyWindow(this->window);
        this->window = nullptr;
    }
    glfwTerminate();
}

void Render::createSyncObjects()
{
    imageAvailableSemaphores.resize(Render::MAX_FRAMES_IN_FLIGHT);
    inFlightFences.resize(Render::MAX_FRAMES_IN_FLIGHT);
    renderFinishedSemaphores.resize(swapchainManager->getImages().size());

    VkSemaphoreCreateInfo semaphoreInfo{};
    semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

    VkFenceCreateInfo fenceInfo{};
    fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;

    VkDevice device = coreVulkan->getDevice();

    for (uint32_t i = 0; i < Render::MAX_FRAMES_IN_FLIGHT; ++i)
    {
        if (
            vkCreateSemaphore(
                device,
                &semaphoreInfo,
                nullptr,
                &imageAvailableSemaphores[i]
            ) != VK_SUCCESS ||
            vkCreateFence(
                device,
                &fenceInfo,
                nullptr,
                &inFlightFences[i]
            ) != VK_SUCCESS
        )
        {
            throw std::runtime_error("failed to create frame sync objects!");
        }
    }

    for (uint32_t i = 0; i < renderFinishedSemaphores.size(); ++i)
    {
        if (vkCreateSemaphore(
                device,
                &semaphoreInfo,
                nullptr,
                &renderFinishedSemaphores[i]
            ) != VK_SUCCESS)
        {
            throw std::runtime_error("failed to create renderFinished semaphore!");
        }
    }
}

void Render::initImagesInFlight(uint32_t swapchainImageCount) {
    this->imagesInFlight.assign(swapchainImageCount, VK_NULL_HANDLE);
}

void Render::destroySwapchainDependentResources() {

    if (this->gBufferFramebufferManager){ delete this->gBufferFramebufferManager; this->gBufferFramebufferManager = nullptr; }
    if (this->deferredLightingFramebufferManager){ delete this->deferredLightingFramebufferManager; this->deferredLightingFramebufferManager = nullptr; }
    if (this->transparentFramebufferManager) { delete this->transparentFramebufferManager; this->transparentFramebufferManager = nullptr; }
    if (this->compositeFramebufferManager) { delete this->compositeFramebufferManager; this->compositeFramebufferManager = nullptr; }
    if (this->graphicsPipeline){ delete this->graphicsPipeline; this->graphicsPipeline = nullptr; }

    if (this->gBufferDescriptorManager) { delete this->gBufferDescriptorManager; this->gBufferDescriptorManager = nullptr; }
    if (this->gBuffer) { gBuffer->destroy(coreVulkan->getDevice()); delete this->gBuffer; this->gBuffer = nullptr;}
    if (this->transparentGBufferDescriptorManager) { delete this->transparentGBufferDescriptorManager; this->transparentGBufferDescriptorManager = nullptr; }
    if (this->transparentGBuffer) { this->transparentGBuffer->destroy(coreVulkan->getDevice()); delete this->transparentGBuffer; this->transparentGBuffer = nullptr; }
    if (this->deferredLightingDescriptorManager) { delete this->deferredLightingDescriptorManager; this->deferredLightingDescriptorManager = nullptr; }
    if (this->deferredLightingBuffer) { this->deferredLightingBuffer->destroy(coreVulkan->getDevice()); delete this->deferredLightingBuffer; this->deferredLightingBuffer = nullptr; }

    if (this->gBufferRenderPassManager){ delete this->gBufferRenderPassManager; this->gBufferRenderPassManager = nullptr; }
    if (this->transparentRenderPassManager){ delete this->transparentRenderPassManager; this->transparentRenderPassManager = nullptr; }
    if (this->deferredLightRenderPassManager){ delete this->deferredLightRenderPassManager; this->deferredLightRenderPassManager = nullptr; }
    if (this->compositeRenderPassManager){ delete this->compositeRenderPassManager; this->compositeRenderPassManager = nullptr; }
}

void Render::recreateSwapChain()
{
    #ifndef NDEBUG
        std::cout << "swap chain recreated" << std::endl;
    #endif

    vkDeviceWaitIdle(coreVulkan->getDevice());

    int width = 0;
    int height = 0;

    glfwGetFramebufferSize(this->window, &width, &height);


    while (width == 0 || height == 0)
    {
        glfwGetFramebufferSize(
            this->window,
            &width,
            &height
        );

        glfwWaitEvents();
    }

    // ------------------------------------------------------------
    // 1. Destroy swapchain-dependent resources
    // ------------------------------------------------------------

    vkFreeCommandBuffers(
        coreVulkan->getDevice(),
        commandManager->getCommandPool(),
        static_cast<uint32_t>(commandManager->getCommandBuffers().size()),
        commandManager->getCommandBuffers().data()
    );

    destroySwapchainDependentResources();

    // ------------------------------------------------------------
    // 2. Recreate swapchain
    // ------------------------------------------------------------

    coreVulkan->updateSwapchainDetails();

    this->swapchainManager->recreate(
        coreVulkan->getGraphicsQueueFamilyIndices(),
        coreVulkan->getSwapchainSupportDetails(),
        coreVulkan->getSurface(),
        this->window,
        {}
    );


    createRenderPasses();
    createSwapchainDependentResources();
    createGraphicsPipelineObjects();

    // ------------------------------------------------------------
    // 4. Recreate command buffers
    // ------------------------------------------------------------

    commandManager->allocateCommandBuffers(
        gBufferFramebufferManager->getFramebuffers()
    );

    // ------------------------------------------------------------
    // 5. Images in flight
    // ------------------------------------------------------------

    initImagesInFlight(
        swapchainManager->getImages().size()
    );
}

void Render::framebufferResizeCallback(GLFWwindow* window, int width, int height) {
    auto app = reinterpret_cast<Render*>(glfwGetWindowUserPointer(window));
    app->framebufferResized = true;
}

Render::~Render() {
    cleanup();
}