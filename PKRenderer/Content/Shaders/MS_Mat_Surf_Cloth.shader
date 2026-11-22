
struct PKMaterialProperties
{
    float4 _Color;
    float4 _SheenColor;
    float _Roughness;
    float _Occlusion;
    float _NormalAmount;
    float _HeightAmount;
    Texture2D<float4> _AlbedoTexture;
    Texture2D<float4> _PBSTexture;
    Texture2D<float4> _NormalMap;
    Texture2D<float4> _HeightMap;
};

#define BxDF_ENABLE_SUBSURFACE
#define BxDF_ENABLE_SHEEN
#define SURF_USE_TANGENTS
#include "includes/SurfaceShaderBase.glsl"

void SURF_FUNCTION_FRAGMENT(float2 uv, inout SurfaceData surf)
{
    //uv += PK_SURF_SAMPLE_PARALLAX_OFFSET(pk_Material._HeightMap, pk_Material._HeightAmount, uv, surf.view_dir);
    float3 pbs_texture_val = SURF_TEX(pk_Material._PBSTexture, uv).xyz;
    surf.roughness = pbs_texture_val.SRC_ROUGHNESS * pk_Material._Roughness;
    surf.occlusion = lerp(1.0f, pbs_texture_val.SRC_OCCLUSION, pk_Material._Occlusion);
    surf.subsurface = 0.1f.xxx;
    surf.sheen = pk_Material._SheenColor.rgb;
    surf.normal = SURF_SAMPLE_NORMAL(pk_Material._NormalMap, pk_Material._NormalAmount, uv);
    surf.albedo = SURF_TEX(pk_Material._AlbedoTexture, uv).rgb * pk_Material._Color.rgb;
};
