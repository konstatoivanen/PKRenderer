#pragma once
#include "Core/Rendering/RenderingFwd.h"

namespace PK::App
{
    struct ComponentTransform;

    struct IBatcher
    {
        virtual ~IBatcher() = default;
        virtual void BeginCollectDrawCalls() = 0;
        virtual void EndCollectDrawCalls(RenderGraphExt graph) = 0;
        virtual uint32_t BeginNewGroup() = 0;
        virtual void SubmitMeshStaticDraw(ComponentTransform* transform,
            ShaderAsset* shader,
            Material* material,
            MeshStatic* mesh,
            uint16_t submesh,
            uint32_t userdata,
            uint16_t sortDepth) = 0;

        virtual void RenderGroup(RenderGraphExt graph,
            uint32_t group, 
            ShaderSelector* pSelector = nullptr, 
            FixedFunctionShaderAttributes* overrideAttributes = nullptr) = 0;
    };
}
