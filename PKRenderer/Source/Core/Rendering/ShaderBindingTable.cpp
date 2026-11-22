#include "PrecompiledHeader.h"
#include "Core/RHI/RHInterfaces.h"
#include "Core/Rendering/RenderGraphExt.h"
#include "Core/Rendering/ShaderAsset.h"
#include "ShaderBindingTable.h"

namespace PK
{
    void ShaderBindingTable::Validate(RenderGraphExt graph, QueueType queue, ShaderAsset* shader, ShaderSelector* pSelector)
    {
        ShaderSelector selector{};

        if (pSelector)
        {
            selector = *pSelector;
        }

        selector.SetBlock(graph->GetResourceState());

        auto variantIndex = shader->GetRHIIndex(selector);
        auto newHash = shader->GetAssetHash();

        if (pipelineHash != newHash || currentVariantIndex != (uint32_t)variantIndex)
        {
            pipelineHash = newHash;
            currentVariantIndex = (uint32_t)variantIndex;
            tableInfo = shader->GetRHI(currentVariantIndex)->GetShaderBindingTableInfo();
            RHI::ValidateBuffer(buffer, tableInfo.totalTableSize, BufferUsage::Vram | BufferUsage::ShaderBindingTable, "ShaderBindingTable");
            graph.UploadBufferData(queue, buffer.get(), tableInfo.handleData);
        }
    }
}
