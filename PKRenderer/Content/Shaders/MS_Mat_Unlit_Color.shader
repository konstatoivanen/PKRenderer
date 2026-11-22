
#pragma pk_program PK_META_PASS_FORWARD Fragment ForwardFs
#pragma pk_ztest PK_META_PASS_FORWARD Equal
#pragma pk_zwrite PK_META_PASS_FORWARD False
#pragma pk_cull PK_META_PASS_FORWARD Back

#pragma pk_program PK_META_PASS_GBUFFER Fragment GBufferFs
#pragma pk_ztest PK_META_PASS_GBUFFER GreaterEqual
#pragma pk_zwrite PK_META_PASS_GBUFFER True
#pragma pk_cull PK_META_PASS_GBUFFER Back
#pragma pk_color_mask PK_META_PASS_GBUFFER RGBA

#pragma pk_program PK_META_PASS_GIVOXELIZE Fragment GIVoxelizeFs
#pragma pk_ztest PK_META_PASS_GIVOXELIZE Off
#pragma pk_zwrite PK_META_PASS_GIVOXELIZE False
#pragma pk_cull PK_META_PASS_GIVOXELIZE Off

#pragma pk_export_struct PKMaterialProperties

#define PK_MESHLET_USE_FUNC_CULL 1
#define PK_INSTANCING_PROPERTY_STRUCT PKMaterialProperties

struct PKMaterialProperties
{
    float4 _Color;
    float4 _ColorVoxelize;
};

#if defined(PK_META_PASS_GBUFFER)
struct UnlitVertexUserData
{
    float3 vs_Normal : NORMAL0;
};
#define PK_MESHLET_VERTEX_USER_DATA UnlitVertexUserData
#endif

#include "includes/GBuffers.glsl"
#include "includes/Meshlets.glsl"
#include "includes/SceneGIVX.glsl"

bool PK_MESHLET_FUNC_CULL(PKMeshTaskPayload payload, const PKMeshlet meshlet)
{
    return Meshlet_Cull_Cone(meshlet, pk_View.ViewWorldOrigin.xyz);
}

void PK_MESHLET_FUNC_VERTEX(uint vertex_index, PKMeshTaskPayload payload, PKVertex vertex, inout PKMeshletVertexVaryings outVaryings)
{
    outVaryings.sv_Position = ObjectToClipPos(vertex.position);
    #if defined(PK_META_PASS_GBUFFER)
    outVaryings.userdata.vs_Normal = ObjectToWorldVec(vertex.normal);
    #endif
}

float4 ForwardFs(PKMeshletVertexVaryings vout) : SV_Target0
{
    PK_INSTANCING_ASSIGN_FRAGMENT_LOCALS(vout);
    return pk_Material._Color;
}

float4 GBufferFs(PKMeshletVertexVaryings vout) : SV_Target0
{
    return EncodeGBufferWorldNR(vout.userdata.vs_Normal, 0.0f, 0.0f);
}

void GIVoxelizeFs(PKMeshletVertexVaryings vout)
{
    PK_INSTANCING_ASSIGN_FRAGMENT_LOCALS(vout);
    GI_VX_Store(GI_VX_FragToWorld(vout.sv_Position.xyz), pk_Material._ColorVoxelize);
}
