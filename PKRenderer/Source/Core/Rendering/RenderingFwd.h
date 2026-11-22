#pragma once
#include "Core/RHI/RHI.h"

namespace PK
{
    // Wrapper types & utilities
    struct TextureAsset;
    struct ShaderAsset;
    struct ShaderSelector;
    struct Material;
    struct MaterialTarget;
    struct Font;
    struct FontStyle;
    struct FontRect;
    struct FontGeometryInfo;
    struct SubMesh;
    struct MeshDescriptor;
    struct MeshletsDescriptor;
    struct MeshStaticDescriptor;
    struct IMesh;
    struct IMeshlets;
    struct IRayTracingGeometry;
    struct MeshStaticAllocator;
    struct MeshStatic;
    struct Mesh;
    struct IESProfileAtlas;
    struct IESProfile;
    struct ConstantBuffer;
    struct RenderGraphExt;
    struct ShaderBindingTable;
    struct ShaderProperty;
    struct ShaderPropertyLayout;
    struct ShaderPropertyWriter;
    struct ShaderPropertyBlock;
    struct Window;

    typedef Ref<TextureAsset> TextureAssetRef;
    typedef Ref<ShaderAsset> ShaderAssetRef;
    typedef Ref<Material> MaterialRef;
    typedef Ref<Font> FontRef;
    typedef Ref<Mesh> MeshRef;
    typedef Ref<MeshStatic> MeshStaticRef;
    typedef Ref<IESProfileAtlas> IESProfileAtlasRef;
    typedef Ref<IESProfile> IESProfileRef;
    typedef Ref<ConstantBuffer> ConstantBufferRef;
    typedef Unique<Window> WindowScope;
}
