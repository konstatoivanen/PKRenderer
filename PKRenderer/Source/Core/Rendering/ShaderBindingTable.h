#pragma once
#include "Core/Base/NoCopy.h"
#include "Core/RHI/Layout.h"
#include "Core/Rendering/RenderingFwd.h"

namespace PK
{
    // @TODO Refactor ray tracing pipelines & sbts to allow for more flexible arrangment
    // This should be a "temporary" utility class for handling pipeline versioning
    struct ShaderBindingTable : public NoCopy
    {
        RHIBufferRef buffer = nullptr;
        ShaderBindingTableInfo tableInfo{};
        uint64_t pipelineHash = 0ull;
        uint32_t currentVariantIndex = 0u;
        void Validate(RenderGraphExt graph, QueueType queue, ShaderAsset* shader, ShaderSelector* pSelector = nullptr);
    };
}
