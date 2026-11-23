#include "PrecompiledHeader.h"
#include "Core/ECS/EntityDatabase.h"
#include "Core/ControlFlow/Sequencer.h"
#include "Core/Rendering/ShaderAsset.h"
#include "App/ECS/EntityViewMeshStatic.h"
#include "App/Renderer/RenderView.h"
#include "App/Renderer/HashCache.h"
#include "App/Renderer/EntityCulling.h"
#include "App/Renderer/IBatcher.h"
#include "App/Renderer/RenderPipelineBase.h"
#include "EngineDrawGeometry.h"

namespace PK::App
{
    EngineDrawGeometry::EngineDrawGeometry(EntityDatabase* entityDb, Sequencer* sequencer) :
        m_entityDb(entityDb),
        m_sequencer(sequencer)
    {
    }

    void EngineDrawGeometry::Step(RenderPipelineEvent* renderEvent)
    {
        auto view = renderEvent->context->views[0];

        switch (renderEvent->type)
        {
            case RenderPipelineEvent::CollectDraws:
            {
                RequestEntityCullFrustum cullRequest;
                cullRequest.mask = ScenePrimitiveFlags::Mesh;
                cullRequest.matrix = view->worldToClip;
                m_sequencer->Next(this, renderEvent->context->frameArena, &cullRequest);
                view->primaryPassGroup = 0xFFFFFFFF;

                if (cullRequest.GetCount() > 0)
                {
                    view->primaryPassGroup = renderEvent->context->batcher->BeginNewGroup();

                    for (auto i = 0u; i < cullRequest.GetCount(); ++i)
                    {
                        auto& info = cullRequest[i];
                        const auto entity = m_entityDb->Query<EntityViewMeshStatic>(info.entityId);

                        for (const auto& kv : entity.materials->materials)
                        {
                            renderEvent->context->batcher->SubmitMeshStaticDraw(
                                entity.transform,
                                kv.material->GetShader(),
                                kv.material.get(), 
                                entity.staticMesh->sharedMesh.get(), 
                                (uint16_t)kv.submesh, 
                                0u, 
                                info.depth);
                        }
                    }
                }
            }
            return;
            case RenderPipelineEvent::Depth:
            {
                FixedFunctionShaderAttributes depthAttributes{};
                depthAttributes.depthStencil.depthWriteEnable = true;
                depthAttributes.depthStencil.depthCompareOp = Comparison::GreaterEqual;
                depthAttributes.rasterization.cullMode = CullMode::Back;

                ShaderSelector selector{};
                selector.SetPass(HashCache::Get()->PK_META_PASS_GBUFFER);
                renderEvent->context->batcher->RenderGroup(renderEvent->graph, view->primaryPassGroup, &selector, &depthAttributes);
            }
            return;
            case RenderPipelineEvent::GBuffer:
            {
                ShaderSelector selector{};
                selector.SetPass(HashCache::Get()->PK_META_PASS_GBUFFER);
                renderEvent->context->batcher->RenderGroup(renderEvent->graph, view->primaryPassGroup, &selector);
            }
            return;
            case RenderPipelineEvent::ForwardOpaque:
            {
                ShaderSelector selector{};
                selector.SetPass(HashCache::Get()->PK_META_PASS_FORWARD);
                renderEvent->context->batcher->RenderGroup(renderEvent->graph, view->primaryPassGroup, &selector);
            }
            return;
            default: return;
        }
    }
}
