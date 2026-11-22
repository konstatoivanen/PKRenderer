#pragma once
#include "Core/Base/Containers/InitializerList.h"
#include "Core/Math/Forward.h"
#include "Core/RHI/RHInterfaces.h"
#include "Core/Rendering/RenderingFwd.h"

namespace PK
{
    template<typename T>
    struct StagingBufferView
    {
        // A thin write wrapper to prevent reads from the buffer.
        // Buffer reads will cause an uncached read and stall through the PCIe BAR0 which is very bad.
        struct RestrictedElement
        {
            T* ptr;
            inline explicit RestrictedElement(T* ptr) noexcept : ptr(ptr) {}
            RestrictedElement(const RestrictedElement&) = delete;
            RestrictedElement& operator=(const RestrictedElement&) = delete;
            inline RestrictedElement& operator=(const T& value) noexcept { *ptr = value; return *this; }
            inline RestrictedElement& operator=(T&& value) noexcept { *ptr = static_cast<T&&>(value); return *this; }
        };

        RHIBuffer* stage = nullptr;
        T* data = nullptr;
        size_t offset = 0ull;
        size_t size = 0ull;
        size_t count = 0ull;

        [[nodiscard]] inline RestrictedElement operator[](size_t index) noexcept { return RestrictedElement(data + index); }
    };

    // Extended wrapper class with utility functions beyond the pure virtual interface
    struct RenderGraphExt
    {
        RHIGraph* graph;
        
        RenderGraphExt() : graph(nullptr) {}
        RenderGraphExt(RHIGraph* graph) : graph(graph) {}

        operator RHIGraph* () const { return graph; }
        RHIGraph* operator->() { return graph; }

        void SetViewPort(const uint4& rect);
        void SetScissor(const uint4& rect);

        void SetFixedStateAttributes(const FixedFunctionShaderAttributes* attribs);

        void SetShaderBindingTable(ShaderBindingTable* bindingTable);

        void SetShader(const ShaderAsset* shader, ShaderSelector* pSelector = nullptr);

        void SetRenderTarget(const initializer_list<RenderTargetBinding>& targets, bool updateViewPort);
        void SetRenderTarget(const RenderTargetBinding& binding, bool updateViewPort = false);
        void SetRenderTarget(const uint2& resolution, uint32_t layerCount);

        void SetVertexStreams(const VertexStreamLayout& layout);

        void Blit(const ShaderAsset* shader, ShaderSelector* pSelector = nullptr);
        void Blit(const ShaderAsset* shader, uint32_t instanceCount, uint32_t firstInstance, ShaderSelector* pSelector = nullptr);
        void Dispatch(QueueType queue, const ShaderAsset* shader, uint3 dimensions, ShaderSelector* pSelector = nullptr);
        void Dispatch(QueueType queue, const ShaderAsset* shader, uint32_t variantIndex, uint3 dimensions);
        void DispatchRays(QueueType queue, const ShaderAsset* shader, uint3 dimensions, ShaderSelector* pSelector = nullptr);

        void UploadBufferData(QueueType queue, RHIBuffer* buffer, const void* data, size_t offset = 0ull, size_t size = 0ull);

        template<typename T>
        StagingBufferView<T> BeginBufferWrite([[maybe_unused]] RHIBuffer* buffer, size_t offset = 0ull, size_t count = 0ull)
        {
            StagingBufferView<T> view;
            view.offset = offset * sizeof(T);
            view.count = count ? count : (buffer->GetSize() / sizeof(T));
            view.size = view.count * sizeof(T);
            view.stage = graph->AcquireStagingBuffer(view.size);
            view.data = reinterpret_cast<T*>(view.stage->GetMappedPtr());
            return view;
        }

        template<typename T>
        void EndBufferWrite(QueueType queue, RHIBuffer* buffer, const StagingBufferView<T>& view)
        {
            if (view.stage && view.size)
            {
                graph->CopyBuffer(queue, buffer, view.stage, 0ull, view.offset, view.size);
                graph->ReleaseStagingBuffer(view.stage);
            }
        }

        void UploadTexture(QueueType queue, RHITexture* texture, const void* data, size_t size, TextureDataRegion* regions, uint32_t regionCount);
        void UploadTexture(QueueType queue, RHITexture* texture, const void* data, size_t size, uint32_t level, uint32_t layer, uint32_t layers);

        void SetMesh(const IMesh* mesh);
        void DrawMesh(const IMesh* mesh, int32_t submesh, uint32_t instanceCount, uint32_t firstInstance);
        void DrawMesh(const IMesh* mesh, int32_t submesh);
        void DrawMesh(const IMesh* mesh, int32_t submesh, const ShaderAsset* shader, ShaderSelector* pSelector = nullptr);
        void DrawMesh(const IMesh* mesh, int32_t submesh, const ShaderAsset* shader, uint32_t instanceCount, uint32_t firstInstance, ShaderSelector* pSelector = nullptr);
        void DrawMeshIndirect(const IMesh* mesh, const RHIBuffer* indirectArguments, size_t offset, uint32_t drawCount, uint32_t stride);

        void BeginStatScope(NameID name, const float4& color);
        void EndStatScope();
    };
}
