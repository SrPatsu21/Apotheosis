#pragma once

#include "../../render/GraphicsPipelineManager.hpp"

class CompositePipelineLayoutProvider
{
public:

    GraphicsPipelineManager::PipelineFlags createPipelineLayouts(
        GraphicsPipelineManager& manager,
        const PipelineCreationContext& ctx
    );
};