#include "PrecompiledHeader.h"
#include "Core/Base/Sort.h"
#include "Core/CLI/Log.h"
#include "Core/RHI/RHInterfaces.h"
#include "Core/Rendering/RenderGraphExt.h"
#include "Core/Rendering/ShaderAsset.h"
#include "Core/Rendering/Material.h"
#include "App/ECS/ComponentTransform.h"
#include "App/Renderer/HashCache.h"
#include "BatcherMeshStatic.h"

namespace PK::App
{
    struct PKDrawInfo
    {
        uint16_t material;
        uint16_t uniformScale;
        uint32_t transform;
        uint32_t submesh;
        uint32_t userdata;
    };

    static PKDrawInfo PackPKDrawInfo(uint16_t material, float uniformScale, uint32_t transform, uint32_t submesh, uint32_t userdata)
    {
        PKDrawInfo info;
        info.material = material;
        info.uniformScale = math::f32tof16(uniformScale);
        info.transform = transform;
        info.submesh = submesh;
        info.userdata = userdata;
        return info;
    }

    BatcherMeshStatic::BatcherMeshStatic() : m_transforms(1024u, 3u)
    {
        PK_LOG_VERBOSE_FUNC();
        m_matrices = RHI::CreateBuffer<float3x4>(1024ull, BufferUsage::Vram, "Batching.Matrices");
        m_indices = RHI::CreateBuffer<PKDrawInfo>(1024ull, BufferUsage::Vram, "Batching.DrawInfos");
        m_properties = RHI::CreateBuffer(16384ull, BufferUsage::Vram, "Batching.MaterialProperties");
        m_tasklets = RHI::CreateBuffer<uint2>(4096u, BufferUsage::Vram, "Batching.Meshlet.Tasklets");
    }

    void BatcherMeshStatic::AssetConstruct(MeshStatic* memory, const char* filepath)
    {
        Memory::Construct(memory, &m_meshAllocator, filepath);
    }

    void BatcherMeshStatic::BeginCollectDrawCalls()
    {
        for (auto i = 0u; i < m_shaders.GetCount(); ++i)
        {
            m_shaders[i].materialFirstIndex = 0ull;
            m_shaders[i].materialCount = 0ull;
        }

        m_taskletCount = 0u;
        m_groupIndex = 0u;
        m_groupCount = 0u;
        m_drawInfoCount = 0u;
        m_materials.ClearFast();
        m_transforms.ClearFast();
        m_drawArena.Clear();
        m_resolvedGroups = nullptr;
        m_drawInfos = m_drawArena.GetHead<DrawInfo>();
    }

    void BatcherMeshStatic::UploadTransforms(RenderGraphExt graph)
    {
        RHI::ValidateBuffer<float3x4>(m_matrices, m_transforms.GetCapacity());
        auto matrixView = graph.BeginBufferWrite<float3x4>(m_matrices.get(), 0u, m_transforms.GetCount());

        for (auto index = 0u; index < m_transforms.GetCount(); ++index) 
        {
            matrixView[index] = m_transforms[index]->localToWorld;
        }

        graph.EndBufferWrite(QueueType::Transfer, m_matrices.get(), matrixView);
    }

    void BatcherMeshStatic::UploadMaterials(RenderGraphExt graph)
    {
        auto buffsize = 0ull;

        for (auto i = 0u; i < m_shaders.GetCount(); ++i)
        {
            const auto shaderBatch = &m_shaders[i];

            if (shaderBatch->GetSize() > 0)
            {
                shaderBatch->materialFirstIndex = (uint32_t)((buffsize + shaderBatch->materialStride - 1ull) / shaderBatch->materialStride);
                buffsize = shaderBatch->GetOffset();
                buffsize += shaderBatch->GetSize();
            }
        }

        if (buffsize > 0)
        {
            RHI::ValidateBuffer(m_properties, buffsize);
            auto propertyView = graph.BeginBufferWrite<char>(m_properties.get(), 0ull, buffsize);

            for (auto i = 0u; i < m_materials.GetCount(); ++i)
            {
                const auto materialRef = &m_materials[i];
                const auto shaderBatch = &m_shaders[materialRef->shaderIndex];

                if (shaderBatch->GetSize() > 0)
                {
                    auto destination = propertyView.data + shaderBatch->GetOffset();
                    materialRef->reference->CopyTo(destination + materialRef->batchIndex * shaderBatch->materialStride);
                }
            }

            graph.EndBufferWrite(QueueType::Transfer, m_properties.get(), propertyView);
        }
    }

    void BatcherMeshStatic::UploadDrawIndices(RenderGraphExt graph)
    {
        m_resolvedGroups = m_drawArena.Allocate<PassGroup>(m_groupIndex);

        RHI::ValidateBuffer<PKDrawInfo>(m_indices, math::max(1024u, m_drawInfoCount));
        RHI::ValidateBuffer<uint2>(m_tasklets, m_taskletCount);

        auto taskletView = graph.BeginBufferWrite<uint2>(m_tasklets.get(), 0u, m_taskletCount);
        auto indexView = graph.BeginBufferWrite<PKDrawInfo>(m_indices.get(), 0u, m_drawInfoCount);
        const auto* lastInfo = &m_drawInfos[0];
        auto passDrawCalls = m_drawArena.GetHead<DrawCall>();

        auto taskletCount = 0u;
        auto taskletDrawStart = 0u;

        for (auto i = 0u; i < m_drawInfoCount; ++i)
        {
            const auto* info = m_drawInfos + i;

            // Begin new groups and/or draw calls if unbatchable
            {
                if (info->group != lastInfo->group || info->shader != lastInfo->shader)
                {
                    m_drawArena.New<DrawCall>(DrawCall({ m_shaders[lastInfo->shader].reference, { taskletDrawStart, taskletCount - taskletDrawStart } }));
                    taskletDrawStart = taskletCount;
                }

                if (info->group != lastInfo->group)
                {
                    m_resolvedGroups[m_groupCount++] = { passDrawCalls, m_drawArena.GetHeadDelta(passDrawCalls) };
                    passDrawCalls = m_drawArena.GetHead<DrawCall>();
                }

                lastInfo = info;
            }

            // Write draw info & tasklet buffers.
            {
                const auto& submesh = m_meshAllocator.GetSubmesh(info->submesh);
                const auto taskCount = (submesh.meshletCount + PK_RHI_MAX_MESHLETS_PER_TASK - 1u) / PK_RHI_MAX_MESHLETS_PER_TASK;

                indexView[i] = PackPKDrawInfo
                (
                    (uint16_t)m_shaders[info->shader].materialFirstIndex + info->material,
                    m_transforms[info->transform]->minUniformScale,
                    info->transform, 
                    submesh.meshletSubmesh,
                    info->userdata
                );

                for (auto j = 0u; j < taskCount; ++j)
                {
                    auto taskletMeshletCount = math::min(PK_RHI_MAX_MESHLETS_PER_TASK, submesh.meshletCount - j * PK_RHI_MAX_MESHLETS_PER_TASK);
                    taskletView[taskletCount++] =
                    {
                        submesh.meshletFirst + j * PK_RHI_MAX_MESHLETS_PER_TASK,
                        (i & 0xFFFFFFu) | ((taskletMeshletCount & 0xFF) << 24u)
                    };
                }
            }
        }

        m_drawArena.New<DrawCall>(DrawCall({ m_shaders[lastInfo->shader].reference, { taskletDrawStart, taskletCount - taskletDrawStart } }));
        m_resolvedGroups[m_groupCount++] = { passDrawCalls, m_drawArena.GetHeadDelta(passDrawCalls) };

        graph.EndBufferWrite(QueueType::Transfer, m_indices.get(), indexView);
        graph.EndBufferWrite(QueueType::Transfer, m_tasklets.get(), taskletView);
    }

    void BatcherMeshStatic::EndCollectDrawCalls(RenderGraphExt graph)
    {
        if (m_drawInfoCount == 0u)
        {
            return;
        }

        auto drawInfoBeg = m_drawInfos + 0u;
        auto drawInfoEnd = m_drawInfos + m_drawInfoCount;
        PK::IntroSort(drawInfoBeg, drawInfoEnd);

        UploadTransforms(graph);
        UploadMaterials(graph);
        UploadDrawIndices(graph);

        auto hash = HashCache::Get();
        RHI::SetBuffer(hash->pk_Meshlet_Tasklets, m_tasklets.get());
        RHI::SetBuffer(hash->pk_Instancing_Transforms, m_matrices.get());
        RHI::SetBuffer(hash->pk_Instancing_Indices, m_indices.get());
        RHI::SetBuffer(hash->pk_Instancing_Properties, m_properties.get());
    }

    void BatcherMeshStatic::SubmitMeshStaticDraw(ComponentTransform* transform,
        ShaderAsset* shader,
        Material* material,
        MeshStatic* mesh,
        uint16_t submesh,
        uint32_t userdata,
        uint16_t sortDepth)
    {
        PK_FATAL_ASSERT(mesh->GetAllocator() == &m_meshAllocator, "Cannot submit draws for meshes not registered in the scene mesh of this geometry batcher!");

        auto info = m_drawArena.Allocate<DrawInfo>(1u);
        info->shader = (uint16_t)m_shaders.Add({ shader, 0ull, 0ull });
        info->material = 0u;
        info->transform = (uint16_t)m_transforms.Add(transform);
        info->submesh = (uint16_t)mesh->GetGlobalSubmeshIndex(submesh);
        info->userdata = userdata;
        info->group = m_groupIndex - 1;
        info->sortDepth = sortDepth;

        if (material)
        {
            auto& shaderBatch = m_shaders[info->shader];

            if (shaderBatch.materialStride == 0ull)
            {
                shaderBatch.materialStride = material->GetPropertyStride();
            }

            auto materialIndex = 0u;
            if (m_materials.Add({ material, 0ull, 0ull }, &materialIndex))
            {
                m_materials[materialIndex].batchIndex = shaderBatch.materialCount++;
                m_materials[materialIndex].shaderIndex = info->shader;
            }

            info->material = (uint16_t)m_materials[materialIndex].batchIndex;
        }

        auto meshletCount = mesh->GetSubmesh(submesh).meshletCount;
        m_taskletCount += (meshletCount + PK_RHI_MAX_MESHLETS_PER_TASK - 1u) / PK_RHI_MAX_MESHLETS_PER_TASK;
        m_drawInfoCount++;
    }

    void BatcherMeshStatic::RenderGroup(RenderGraphExt graph, 
        uint32_t group, 
        ShaderSelector* pSelector,
        FixedFunctionShaderAttributes* overrideAttributes)
    {
        if (group < m_groupCount)
        {
            ShaderSelector selector{};

            if (pSelector)
            {
                selector = *pSelector;
            }

            selector.SetBlock(graph->GetResourceState());

            auto hash = HashCache::Get();
            RHI::SetBuffer(hash->pk_Meshlet_Submeshes, m_meshAllocator.GetMeshletSubmeshBuffer());
            RHI::SetBuffer(hash->pk_Meshlets, m_meshAllocator.GetMeshletBuffer());
            RHI::SetBuffer(hash->pk_Meshlet_Vertices, m_meshAllocator.GetMeshletVertexBuffer());
            RHI::SetBuffer(hash->pk_Meshlet_Indices, m_meshAllocator.GetMeshletIndexBuffer());

            const auto& passGroup = m_resolvedGroups[group];
            auto shaderIndex = 0u;

            for (auto i = 0u; i < passGroup.count; ++i)
            {
                const auto& dc = passGroup.drawCalls[i];
                const auto shader = dc.shader;

                if (shader->TryGetRHIIndex(selector, shaderIndex))
                {
                    RHI::SetConstant<uint>(hash->pk_Meshlet_DispatchOffset, (uint32_t)dc.indices.offset);

                    auto pVariant = shader->GetRHI((uint32_t)shaderIndex);
                    auto& attributes = shader->GetFixedFunctionAttributes(selector.pass);
                    graph.SetFixedStateAttributes(overrideAttributes ? overrideAttributes : &attributes);
                    graph->SetShader(pVariant);
                    graph->DrawMeshTasks({ (uint32_t)dc.indices.count, 1u, 1u });
                }
            }
        }
    }
}
