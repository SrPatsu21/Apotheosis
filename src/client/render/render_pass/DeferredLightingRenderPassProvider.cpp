#include "DeferredLightingRenderPassProvider.hpp"

#include "../../vulkan_core/render_pass/RenderPassHelper.hpp"

void DeferredLightingRenderPassProvider::build(
    RenderPassManager::Description& description,
    VkSampleCountFlagBits msaaSamples
) {
    // Two single-sample targets: opaque light, then transparent light.
    // Each stores the light that reached that surface, not albedo * light.
    const uint32_t opaqueAttachment =
        RenderPassHelper::addColorAttachment(
            description,
            VK_FORMAT_R16G16B16A16_SFLOAT,
            msaaSamples,
            VK_ATTACHMENT_STORE_OP_STORE,
            VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
        );

    const uint32_t transparentAttachment =
        RenderPassHelper::addColorAttachment(
            description,
            VK_FORMAT_R16G16B16A16_SFLOAT,
            msaaSamples,
            VK_ATTACHMENT_STORE_OP_STORE,
            VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
        );

    const uint32_t subpass =
        RenderPassHelper::addSubpass(
            description
        );

    RenderPassHelper::addColorAttachment(
        description,
        subpass,
        opaqueAttachment
    );

    RenderPassHelper::addColorAttachment(
        description,
        subpass,
        transparentAttachment
    );

    VkSubpassDependency dependency{};
    dependency.srcSubpass = VK_SUBPASS_EXTERNAL;
    dependency.dstSubpass = subpass;
    dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dependency.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    dependency.dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    dependency.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    dependency.dependencyFlags = VK_DEPENDENCY_BY_REGION_BIT;

    RenderPassHelper::addDependency(
        description,
        dependency
    );
}