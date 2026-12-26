#include "LightingPipelineProvider.hpp"
#include "../../render/GraphicsPipelineManager.hpp"
#include "../../vulkan_core/graphics_pipeline/GraphicsPipelineHelper.hpp"
#include "../pipeline_layouts/LightingPipelineLayoutProvider.hpp"

#include <cstddef>

void LightingPipelineProvider::createPipelines(
    GraphicsPipelineManager& manager,
    const PipelineCreationContext& ctx
)
{
    #ifndef NDEBUG
        if (ctx.config == nullptr)
        {
            throw std::runtime_error(
                "DeferredLightingPipelineProvider requires ConfigTable"
            );
        }

        if (ctx.gBufferLayout == VK_NULL_HANDLE)
        {
            throw std::runtime_error(
                "DeferredLightingPipelineProvider requires GBuffer layout"
            );
        }
    #endif

    // sampler2D and sampler2DMS are different types, and gl_SampleID is
    // only valid when the lighting pass itself is multisampled.
    const bool geometryMultisampled =
        ctx.geometrySamples != VK_SAMPLE_COUNT_1_BIT;
    const bool lightMultisampled =
        ctx.lightSamples != VK_SAMPLE_COUNT_1_BIT;
    const bool hardware =
        ctx.config->rayTracing.backend == Config::RayTracingBackend::Hardware;

    const char* fragmentShader = "shaders/deferred_lighting.frag.glsl.spv";

    if (hardware && geometryMultisampled && lightMultisampled)
        fragmentShader = "shaders/deferred_lighting_rayquery_geo_light_ms.frag.glsl.spv";
    else if (hardware && lightMultisampled)
        fragmentShader = "shaders/deferred_lighting_rayquery_light_ms.frag.glsl.spv";
    else if (hardware && geometryMultisampled)
        fragmentShader = "shaders/deferred_lighting_rayquery_ms.frag.glsl.spv";
    else if (hardware)
        fragmentShader = "shaders/deferred_lighting_rayquery.frag.glsl.spv";
    else if (geometryMultisampled && lightMultisampled)
        fragmentShader = "shaders/deferred_lighting_geo_light_ms.frag.glsl.spv";
    else if (lightMultisampled)
        fragmentShader = "shaders/deferred_lighting_light_ms.frag.glsl.spv";
    else if (geometryMultisampled)
        fragmentShader = "shaders/deferred_lighting_ms.frag.glsl.spv";

    ShaderLoader shader(
        ctx.device,
        "shaders/deferred_lighting.vert.glsl.spv",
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
    // constant_id 1 = geometry samples, geometry multisample shaders only.
    // constant_id 2 = light samples, lighting multisample shaders only.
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

    LightingPipelineLayoutProvider lightingPipelineLayoutProvider;

    VkPipelineLayout pipelineLayout =
        manager.getLayout(
            lightingPipelineLayoutProvider.createPipelineLayouts(
                manager,
                ctx
            )
        );

    // ============================================================
    // Create info
    // ============================================================
    VkPipelineVertexInputStateCreateInfo vertexInput;
    GraphicsPipelineHelper::createEmptyVertexInputState(
        vertexInput
    );

    VkPipelineViewportStateCreateInfo viewportState;
    GraphicsPipelineHelper::createViewportState(
        manager.getViewport(),
        manager.getScissor(),
        viewportState
    );

    VkPipelineMultisampleStateCreateInfo multiSampling;
    GraphicsPipelineHelper::createMultisampleState(
        ctx.lightSamples,
        multiSampling
    );

    // Every configured light sample traces. The geometry pass keeps the
    // helper's lower fraction; this pass does not.
    if (lightMultisampled)
        multiSampling.minSampleShading = 1.0f;

    std::vector<VkDynamicState> dynamicStates = {
        VK_DYNAMIC_STATE_VIEWPORT,
        VK_DYNAMIC_STATE_SCISSOR
    };
    VkPipelineDynamicStateCreateInfo dynamicState;
    GraphicsPipelineHelper::createDynamicState(
        dynamicStates,
        dynamicState
    );

    VkPipelineDepthStencilStateCreateInfo depthStencil{};
    depthStencil.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
    depthStencil.depthTestEnable = VK_FALSE;
    depthStencil.depthWriteEnable = VK_FALSE;
    depthStencil.depthCompareOp = VK_COMPARE_OP_ALWAYS;

    // Opaque light, then transparent light. Both stay unblended.
    VkPipelineColorBlendAttachmentState colorBlendAttachments[2]{};

    for (VkPipelineColorBlendAttachmentState& attachment : colorBlendAttachments)
    {
        attachment.blendEnable = VK_FALSE;
        attachment.colorWriteMask =
            VK_COLOR_COMPONENT_R_BIT |
            VK_COLOR_COMPONENT_G_BIT |
            VK_COLOR_COMPONENT_B_BIT |
            VK_COLOR_COMPONENT_A_BIT;
    }

    VkPipelineColorBlendStateCreateInfo colorBlending{};
    colorBlending.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    colorBlending.logicOpEnable = VK_FALSE;
    colorBlending.logicOp = VK_LOGIC_OP_COPY;
    colorBlending.attachmentCount = 2;
    colorBlending.pAttachments = colorBlendAttachments;

    VkPipelineInputAssemblyStateCreateInfo inputAssembly;
    GraphicsPipelineHelper::createInputAssemblyState(
        VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
        inputAssembly
    );

    VkPipelineRasterizationStateCreateInfo rasterizationState;
    GraphicsPipelineHelper::createRasterizerState(
        VK_CULL_MODE_NONE,
        VK_POLYGON_MODE_FILL,
        rasterizationState
    );

    // ============================================================
    // Pipeline
    // ============================================================

    VkPipeline lightingPipeline;
    GraphicsPipelineHelper::createPipeline(
        ctx.device,
        ctx.lightRenderPass,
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
        lightingPipeline
    );

    // ============================================================
    // Pipeline flags
    // ============================================================

    GraphicsPipelineManager::PipelineFlags lightingFlags =
        GraphicsPipelineManager::PIPE_LIGHTING |
        GraphicsPipelineManager::PIPE_TOPO_TRIANGLES |
        GraphicsPipelineManager::PIPE_CULL_NONE;

    manager.createPipeline(
        lightingFlags,
        lightingPipeline
    );
}