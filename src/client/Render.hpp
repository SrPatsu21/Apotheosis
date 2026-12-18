#pragma once

#include "vulkan_core/CoreVulkan.hpp"
#include "vulkan_core/CoreVulkan.hpp"
#include "vulkan_core/swapchain_framebuffer/SwapchainManager.hpp"
#include "vulkan_core/render_pass/RenderPassManager.hpp"
#include "render/GlobalDescriptorManager.hpp"
#include "scene/camera/CameraBufferManager.hpp"
#include "render/GraphicsPipelineManager.hpp"
#include "vulkan_core/swapchain_framebuffer/FramebufferManager.hpp"
#include "render/command_buffer/CommandManager.hpp"
#include "scene/camera/UniformBufferGlobal.hpp"
#include "resources/material/MaterialDescriptorManager.hpp"
#include "scene/RenderInstanceManager.hpp"
#include "scene/instance/RenderInstanceRegistration.hpp"
#include "resources/ResourceManager.hpp"
#include "scene/instance/RenderInstance.hpp"
#include "scene/instance/InstanceDescriptorManager.hpp"
#include "scene/particle/ParticleInstanceDescriptorManager.hpp"
#include "ConfigTable.hpp"
#include "render/buffers/GBufferDescriptorManager.hpp"
#include "render/buffers/TransparentGBufferDescriptorManager.hpp"
#include "render/buffers/DeferredLightingDescriptorManager.hpp"
#include "scene/light/LightInstanceManager.hpp"

class Render {
public:
    const uint32_t MAX_FRAMES_IN_FLIGHT = 2;
    bool framebufferResized = false;
    Config::ConfigTable config;

    Render();
    int run();

    ~Render();
private:

    //screen width in px
    uint32_t width = 1920;

    // screen height in px
    uint32_t height = 1080;

    uint32_t currentFrame = 0;

    GLFWwindow* window;
    CoreVulkan* coreVulkan;
    SwapchainManager* swapchainManager;

    RenderPassManager* gBufferRenderPassManager, *deferredLightRenderPassManager, *transparentRenderPassManager, *compositeRenderPassManager;
    CameraBufferManager* cameraBufferManager;
    GlobalDescriptorManager* globalDescriptorManager;
    GBuffer* gBuffer;
    DeferredLightingBuffer* deferredLightingBuffer;
    DeferredLightingDescriptorManager* deferredLightingDescriptorManager;
    TransparentGBuffer* transparentGBuffer;
    GBufferDescriptorManager* gBufferDescriptorManager;
    TransparentGBufferDescriptorManager* transparentGBufferDescriptorManager;
    MaterialDescriptorManager* materialDescriptorManager;

    GraphicsPipelineManager* graphicsPipeline;

    FramebufferManager* gBufferFramebufferManager, *deferredLightingFramebufferManager, *transparentFramebufferManager, *compositeFramebufferManager;

    CommandManager* commandManager;

    std::vector<VkSemaphore> imageAvailableSemaphores;
    std::vector<VkSemaphore> renderFinishedSemaphores;
    std::vector<VkFence> inFlightFences;
    std::vector<VkFence> imagesInFlight;

    RenderInstanceManager* renderInstanceManager;
    LightInstanceManager* lightInstanceManager;
    ResourceManager* resourceManager;
    RenderInstanceRegistration* renderInstanceRegistration;
    BufferManager* bufferManager;
    InstanceDescriptorManager* instanceDescriptorManager;
    ParticleInstanceDescriptorManager* particleInstanceDescriptorManager;
    SamplerManager* samplerManagerForStaticTextures;

    std::vector<ParticleData> particlesData = {};

    uint32_t maxMaterials = 1024;
    uint32_t maxbindlessTextures = 2048;
    uint32_t maxInstances = 21080;
    uint32_t maxLightInstances = 32;

    static void framebufferResizeCallback(GLFWwindow* window, int width, int height);

    void initWindow();
    void initVulkan();
    void initImGui();
    void initInstances();
    void drawFrame();
    void cleanup();

    void createCoreVulkan();
    void createSwapchain();
    void createCameraAndSamplers();
    void createDescriptorManagers();
    void createCommandAndSyncObjects();
    void createRenderPasses();
    void createSwapchainDependentResources();
    void createGraphicsPipelineObjects();
    void createSyncObjects();

    void configureRayTracing();

    void initImagesInFlight(uint32_t swapchainImageCount);

    void updateInstances(
        double time,
        double deltaTime
    );

    void destroySwapchainDependentResources();
    void recreateSwapChain();

    //tmp
    // Original (spawn) position of every render instance, captured on the first update.
    std::vector<glm::vec3> instanceBasePositions;
};