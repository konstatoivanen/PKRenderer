
struct PKMaterialProperties
{
    float4 _Color;
    float _Metallic;
    float _Roughness;
    float _Occlusion;
    float _NormalAmount;
    float _HeightAmount;
    Texture2D<float4> _AlbedoTexture;
    Texture2D<float4> _PBSTexture;
    Texture2D<float4> _NormalMap;
    Texture2D<float4> _HeightMap;
};

#define BxDF_ENABLE_SHEEN
#define SURF_USE_TANGENTS

#include "includes/SurfaceShaderBase.glsl"
#include "includes/NoiseBlue.glsl"

void SURF_FUNCTION_FRAGMENT(float2 uv, inout SurfaceData surf)
{
    float height = SURF_TEX(pk_Material._HeightMap, uv).x;
    uv += SURF_MAKE_PARALLAX_OFFSET(height, pk_Material._HeightAmount, surf.view_dir);

    float3 pbs_texture_val = SURF_TEX(pk_Material._PBSTexture, uv).xyz;
    surf.metallic = pbs_texture_val.SRC_METALLIC * pk_Material._Metallic;
    // @TODO this is a hack to fix a bad sand texture. Replace sand mat with a better one & get rid of this.
    surf.roughness = sqrt(pbs_texture_val.SRC_ROUGHNESS * pk_Material._Roughness);
    surf.occlusion = lerp(1.0f, pbs_texture_val.SRC_OCCLUSION, pk_Material._Occlusion);
    surf.normal = SURF_SAMPLE_NORMAL(pk_Material._NormalMap, pk_Material._NormalAmount, uv);
    surf.albedo = SURF_TEX(pk_Material._AlbedoTexture, uv).rgb * pk_Material._Color.rgb;
    surf.depth_bias = SURF_TEX(pk_Material._HeightMap, uv).x * pk_Material._HeightAmount;
    surf.depth_bias = pow3(surf.depth_bias);

    // Add glitter
    float t = GlobalNoiseBlueUv(uv).r;
    t = pow5(t);
    t -= 0.875f;
    t *= 50.0f;
    t = max(0.0f, t);
    surf.roughness -= t;

    surf.sheen_roughness = 0.9f;
    surf.sheen = surf.albedo * 0.2f;
};
