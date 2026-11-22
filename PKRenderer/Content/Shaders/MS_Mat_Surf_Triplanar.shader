
struct PKMaterialProperties
{
    float4 _Color;
    float _Metallic;
    float _Roughness;
    float _Occlusion;
    float _NormalAmount;
    Texture2D<float4> _AlbedoTexture;
    Texture2D<float4> _PBSTexture;
    Texture2D<float4> _NormalMap;
};

#define BxDF_ENABLE_SHEEN
#define BxDF_ENABLE_CLEARCOAT
#define SURF_USE_TANGENTS
#include "includes/SurfaceShaderBase.glsl"

void SURF_FUNCTION_FRAGMENT(float2 uv, inout SurfaceData surf)
{
    float3 pbs_texture_val = SURF_TEX_TRIPLANAR(pk_Material._PBSTexture, SURF_MESH_NORMAL, surf.world_pos * 0.25f).xyz;
    surf.metallic = pbs_texture_val.SRC_METALLIC * pk_Material._Metallic;
    surf.roughness = pbs_texture_val.SRC_ROUGHNESS * pk_Material._Roughness;
    surf.occlusion = lerp(1.0f, pbs_texture_val.SRC_OCCLUSION, pk_Material._Occlusion);
    surf.normal = SURF_SAMPLE_NORMAL_TRIPLANAR(pk_Material._NormalMap, pk_Material._NormalAmount, surf.world_pos * 0.25f);
    surf.albedo = SURF_TEX_TRIPLANAR(pk_Material._AlbedoTexture, SURF_MESH_NORMAL, surf.world_pos * 0.25f).rgb * pk_Material._Color.xyz;
    surf.sheen = float3(0.68f, 0.56f, 0.51f) * 0.5f;
    surf.sheen_roughness = 0.9f;
    surf.clear_coat = 0.2f;
    surf.clear_coat_gloss = 0.0f;
}
