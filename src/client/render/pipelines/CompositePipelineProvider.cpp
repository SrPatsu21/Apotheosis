#include "CompositePipelineProvider.hpp"

#include "../../render/GraphicsPipelineManager.hpp"
#include "../../vulkan_core/graphics_pipeline/GraphicsPipelineHelper.hpp"
#include "../pipeline_layouts/CompositePipelineLayoutProvider.hpp"

#include <cstddef>

void CompositePipelineProvider::createPipelines(
    GraphicsPipelineManager& manager,
    const PipelineCreationContext& ctx
)
{
#ifndef NDEBUG
    if (ctx.deferredLightingLayout == VK_NULL_HANDLE)
        throw std::runtime_error("CompositePipelineProvider requires DeferredLighting layout");

    if (ctx.compositeRenderPass == VK_NULL_HANDLE)
        throw std::runtime_error("CompositePipelineProvider requires Composite render pass");
#endif

    const bool geometryMultisampled =
        ctx.geometrySamples != VK_SAMPLE_COUNT_1_BIT;
    const bool lightMultisampled =
        ctx.lightSamples != VK_SAMPLE_COUNT_1_BIT;

    const char* fragmentShader = "shaders/composite.frag.glsl.spv";
    if (geometryMultisampled && lightMultisampled)
        fragmentShader = "shaders/composite_geo_light_ms.frag.glsl.spv";
    else if (lightMultisampled)
        fragmentShader = "shaders/composite_light_ms.frag.glsl.spv";
    else if (geometryMultisampled)
        fragmentShader = "shaders/composite_ms.frag.glsl.spv";

    ShaderLoader shader(
        ctx.device,
        "shaders/composite.vert.glsl.spv",
        fragmentShader
    );

    VkPipelineShaderStageCreateInfo shaderStages[2];

    GraphicsPipelineHelper::createVertexStage(
        shader.getVertModule(),
        shaderStages[0]
    );

    GraphicsPipelineHelper::createFragmentStage(
        shader.getFragModule(),
        shaderStages[1]
    );

    // constant_id 0 = shadow stride.
    // constant_id 1 = geometry samples. constant_id 2 = light samples.
    const uint32_t geometrySampleCountValue = static_cast<uint32_t>(
        ctx.geometrySamples
    );
    const uint32_t lightSampleCountValue = static_cast<uint32_t>(
        ctx.lightSamples
    );
    uint32_t shadowStride = 1;
    if (ctx.config != nullptr && ctx.config->lighting.shadowStride > 1u)
        shadowStride = ctx.config->lighting.shadowStride;

    struct SpecializationData
    {
        uint32_t stride;
        uint32_t geometrySamples;
        uint32_t lightSamples;
    };

    SpecializationData specializationData{
        shadowStride,
        geometrySampleCountValue,
        lightSampleCountValue
    };

    VkSpecializationMapEntry specializationEntries[3]{};
    uint32_t specializationCount = 0;
    specializationEntries[specializationCount].constantID = 0;
    specializationEntries[specializationCount].offset =
        offsetof(SpecializationData, stride);
    specializationEntries[specializationCount].size = sizeof(uint32_t);
    ++specializationCount;

    if (geometryMultisampled)
    {
        specializationEntries[specializationCount].constantID = 1;
        specializationEntries[specializationCount].offset =
            offsetof(SpecializationData, geometrySamples);
        specializationEntries[specializationCount].size = sizeof(uint32_t);
        ++specializationCount;
    }

    if (lightMultisampled)
    {
        specializationEntries[specializationCount].constantID = 2;
        specializationEntries[specializationCount].offset =
            offsetof(SpecializationData, lightSamples);
        specializationEntries[specializationCount].size = sizeof(uint32_t);
        ++specializationCount;
    }

    VkSpecializationInfo specializationInfo{};
    specializationInfo.mapEntryCount = specializationCount;
    specializationInfo.pMapEntries = specializationEntries;
    specializationInfo.dataSize = sizeof(SpecializationData);
    specializationInfo.pData = &specializationData;

    shaderStages[1].pSpecializationInfo = &specializationInfo;

    // ============================================================
    // Pipeline layout
    // ============================================================

    CompositePipelineLayoutProvider compositePipelineLayoutProvider;

    VkPipelineLayout pipelineLayout =
        manager.getLayout(
            compositePipelineLayoutProvider.createPipelineLayouts(
                manager,
                ctx
            )
        );

    // ============================================================
    // Vertex input
    // ============================================================

    VkPipelineVertexInputStateCreateInfo vertexInput;

    GraphicsPipelineHelper::createEmptyVertexInputState(
        vertexInput
    );

    // ============================================================
    // Viewport
    // ============================================================

    VkPipelineViewportStateCreateInfo viewportState;

    GraphicsPipelineHelper::createViewportState(
        manager.getViewport(),
        manager.getScissor(),
        viewportState
    );

    // ============================================================
    // Multisampling
    // ============================================================

    VkPipelineMultisampleStateCreateInfo multiSampling;

    GraphicsPipelineHelper::createMultisampleState(
        VK_SAMPLE_COUNT_1_BIT,
        multiSampling
    );

    // ============================================================
    // Dynamic state
    // ============================================================

    std::vector<VkDynamicState> dynamicStates = {
        VK_DYNAMIC_STATE_VIEWPORT,
        VK_DYNAMIC_STATE_SCISSOR
    };

    VkPipelineDynamicStateCreateInfo dynamicState;

    GraphicsPipelineHelper::createDynamicState(
        dynamicStates,
        dynamicState
    );

    // ============================================================
    // Depth / stencil
    // ============================================================

    VkPipelineDepthStencilStateCreateInfo depthStencil{};

    depthStencil.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
    depthStencil.depthTestEnable = VK_FALSE;
    depthStencil.depthWriteEnable = VK_FALSE;
    depthStencil.depthCompareOp = VK_COMPARE_OP_ALWAYS;

    // ============================================================
    // Color blend
    // ============================================================

    VkPipelineColorBlendAttachmentState colorBlendAttachment{};

    colorBlendAttachment.blendEnable = VK_FALSE;

    colorBlendAttachment.colorWriteMask =
        VK_COLOR_COMPONENT_R_BIT |
        VK_COLOR_COMPONENT_G_BIT |
        VK_COLOR_COMPONENT_B_BIT |
        VK_COLOR_COMPONENT_A_BIT;

    VkPipelineColorBlendStateCreateInfo colorBlending;
    GraphicsPipelineHelper::createColorBlendState(
        colorBlendAttachment,
        colorBlending
    );

    // ============================================================
    // Input assembly
    // ============================================================

    VkPipelineInputAssemblyStateCreateInfo inputAssembly;

    GraphicsPipelineHelper::createInputAssemblyState(
        VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
        inputAssembly
    );

    // ============================================================
    // Rasterization
    // ============================================================

    VkPipelineRasterizationStateCreateInfo rasterizationState;

    GraphicsPipelineHelper::createRasterizerState(
        VK_CULL_MODE_NONE,
        VK_POLYGON_MODE_FILL,
        rasterizationState
    );

    // ============================================================
    // Pipeline
    // ============================================================

    VkPipeline compositePipeline;

    GraphicsPipelineHelper::createPipeline(
        ctx.device,
        ctx.compositeRenderPass,
        pipelineLayout,
        shaderStages,
        vertexInput,
        inputAssembly,
        viewportState,
        rasterizationState,
        multiSampling,
        depthStencil,
        colorBlending,
        dynamicState,
        compositePipeline
    );

    // ============================================================
    // Pipeline flags
    // ============================================================

    constexpr auto compositeFlags =
        GraphicsPipelineManager::PIPE_COMPOSITE;

    manager.createPipeline(
        compositeFlags,
        compositePipeline
    );
}