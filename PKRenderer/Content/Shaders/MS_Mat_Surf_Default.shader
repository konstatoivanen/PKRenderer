
struct PKMaterialProperties
{
    float4 _Color;
    float4 _EmissionColor;
    float _Metallic;
    float _Roughness;
    float _Occlusion;
    float _NormalAmount;
    float _HeightAmount;
    Texture2D<float4> _AlbedoTexture;
    Texture2D<float4> _PBSTexture;
    Texture2D<float4> _NormalMap;
    Texture2D<float4> _HeightMap;
    Texture2D<float4> _EmissionTexture;
};

#define SURF_USE_TANGENTS
#include "includes/SurfaceShaderBase.glsl"

void SURF_FUNCTION_FRAGMENT(float2 uv, inout SurfaceData surf)
{
    float height = SURF_TEX(pk_Material._HeightMap, uv).x;
    uv += SURF_MAKE_PARALLAX_OFFSET(height, pk_Material._HeightAmount, surf.view_dir);

    //// GI color test code
//#if !defined(SHADER_MESH_TASK)
//    float lval = surf.world_pos.x * 0.025f + pk_View.Time.y * 0.25f;
//    lval -= floor(lval);
//    lval = 1.0f - lval;
//    lval -= 0.75f;
//    lval *= 4.0f;
//    lval = saturate(lval);
//    lval *= pow5(lval);
//    float3 c = HsvToRgb(0.025f, 0.8f, lval * 20.0f);
//    
//    surf.emission = TEMP_SAMPLE_2D(pk_Material._EmissionTexture, pk_SamplerTrilinearRepeatAniso, uv * 4.0f).xxx * c * pk_Material._EmissionColor.rgb;
//#endif

    /*
        float lval = surf.world_pos.y * 2.0f - 0.01f;
        lval -= floor(lval);
        lval = 1.0f - lval;
        lval -= 0.7f;
        lval *= 100.0f;
        lval = saturate(lval);
        lval *= pow5(lval);

        lval *= step(0.1f, surf.world_pos.z + 0.01f - floor(surf.world_pos.z + 0.01f));

        int2 offs = int2(GlobalNoiseBlue(int2(surf.world_pos.yx * 2 + 0.5f)).yz * 256.0f);

        float3 noise0 = GlobalNoiseBlue(int2(surf.world_pos.xz * 0.5f + 0.75f) + int2(pk_View.Time.xy * 0.1f) + offs);

        lval *= step(0.6f, noise0.y);

        float3 e = int3(GlobalNoiseBlue(int2(surf.world_pos.xz * 0.1f)) * 256.0f) / 256.0f;

        float3 c = float3(e.x * 0.1f + 0.5f, 1.0f - e.z * 0.5f, lval * noise0.x * 12.0f);

        float4 K = float4(1.0, 2.0 / 3.0, 1.0 / 3.0, 3.0);
        float3 p = abs(frac(c.xxx + K.xyz) * 6.0 - K.www);
        float3 ecolor = c.z * lerp(K.xxx, clamp(p - K.xxx, 0.0, 1.0), c.y);

        surf.emission = ecolor;
    */

    float3 pbs_texture_val = SURF_TEX(pk_Material._PBSTexture, uv).xyz;
    surf.metallic = pbs_texture_val.SRC_METALLIC * pk_Material._Metallic;
    surf.roughness = pbs_texture_val.SRC_ROUGHNESS * pk_Material._Roughness;
    surf.occlusion = lerp(1.0f, pbs_texture_val.SRC_OCCLUSION, pk_Material._Occlusion);
    surf.normal = SURF_SAMPLE_NORMAL(pk_Material._NormalMap, pk_Material._NormalAmount, uv);
    surf.albedo = SURF_TEX(pk_Material._AlbedoTexture, uv).rgb * pk_Material._Color.xyz;
    surf.depth_bias = SURF_TEX(pk_Material._HeightMap, uv).x * pk_Material._HeightAmount;
}
