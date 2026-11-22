
#pragma pk_program pass_any Compute PostEffectsCompositeCs
#pragma pk_multi_compile pass_any FX_APPLY 0 1 2

#define FX_APPLY_ALL 0
#define FX_APPLY_MASK 1
#define FX_APPLY_DEBUG 2

#include "includes/PostFXColorGrading.glsl"
#include "includes/PostFXFilmGrain.glsl"
#include "includes/PostFXBloom.glsl"
#include "includes/PostFXAutoExposure.glsl"
#include "includes/Common.glsl"
#include "includes/ComputeQuadSwap.glsl"
#include "includes/Noise.glsl"

#if FX_APPLY == FX_APPLY_DEBUG
#include "includes/GBuffers.glsl"
#include "includes/SceneEnv.glsl"
#include "includes/SceneGIVX.glsl"
#include "includes/LightResources.glsl"
#endif

uniform RWTexture2D<float4> pk_Image;

[numthreads(PK_W_ALIGNMENT_16, PK_W_ALIGNMENT_4, 1u)]
void PostEffectsCompositeCs(int2 coord : SV_DispatchThreadID)
{
    const int2 size = pk_Image.GetSize();
    float2 uv = float2(coord + 0.5f.xx) / float2(size);

    float3 color = pk_Image[coord].rgb;

    // Remove nans
    color = -min(-color, 0.0f.xxx);

    float exposure = GetAutoExposure();

    IF_FX_FEATURE_ENABLED(FX_FEAT_VIGNETTE)
    {
        exposure *= Vignette(uv);
    }

    IF_FX_FEATURE_ENABLED(FX_FEAT_BLOOM)
    {
        color = Bloom(color, uv);
    }


    IF_FX_FEATURE_ENABLED(FX_FEAT_TONEMAP)
    {
#if 1
        color = Tonemap_AgX(color, exposure);
#else
        // Applying a bit of desaturation to reduce high intensity value color blowout
        color = Saturate_BT2100(color, 0.96f);
        color = Tonemap_Uchimura(color, exposure);
        color = Saturate_BT2100(color, 0.93f);
#endif
    }

    IF_FX_FEATURE_ENABLED(FX_FEAT_FILMGRAIN)
    {
        color = FilmGrain(float2(coord), color, exposure);
    }

    color = Linear709ToSRGB(color);

    // Prefer lut color grading in apply all mode.
#if FX_APPLY != FX_APPLY_ALL
    IF_FX_FEATURE_ENABLED(FX_FEAT_COLORGRADING)
    {
        color = ApplyColorGrading(color);
    }
#endif

    IF_FX_FEATURE_ENABLED(FX_FEAT_LUTCOLORGRADING)
    {
        color = ApplyLutColorGrading(color);
    }

    // Dither
    {
        float noise = 0.0f;
        noise = InterleavedGradientNoise(coord, pk_View.FrameIndex.x);
        noise = noise * 2.0f - 1.0f;
        noise = sign(noise) - sign(noise) * sqrt(saturate(1.0f - abs(noise)));
        noise = noise / 255.0f;
        color += noise.xxx;
    }

    // Debug previews
#if FX_APPLY == FX_APPLY_DEBUG
    if (uv.x > 0.5 || !IS_FX_FEATURE_ENABLED(FX_FEAT_DEBUG_HALFSCREEN))
    {
        IF_FX_FEATURE_ENABLED(FX_FEAT_DEBUG_ZOOM)
        {
            uv = (uv - 0.5f) * 0.05f + 0.5f;
        }

        IF_FX_FEATURE_ENABLED(FX_FEAT_DEBUG_GI_DIFF)
        {
            color = GI_Evaluate_Diffuse(GI_Load_Resolved(uv), SampleWorldNormal(uv)) * exposure;
        }

        IF_FX_FEATURE_ENABLED(FX_FEAT_DEBUG_GI_SPEC)
        {
            color = GI_Load_Resolved(uv).spec * exposure;
        }

        IF_FX_FEATURE_ENABLED(FX_FEAT_DEBUG_GI_VX)
        {
            float depth = SampleViewDepth(uv);
            float4 voxel = GI_VX_Load(UvToWorldPos(uv, depth), 1.0f);
            voxel.rgb *= SafePositiveRcp(voxel.a);
            color = voxel.rgb * exposure;
        }

        IF_FX_FEATURE_ENABLED(FX_FEAT_DEBUG_NORMAL)
        {
            color = SampleWorldNormal(uv) * 0.5f + 0.5f;
        }

        IF_FX_FEATURE_ENABLED(FX_FEAT_DEBUG_ROUGHNESS)
        {
            color = SampleRoughness(uv).xxx;
        }

        IF_FX_FEATURE_ENABLED(FX_FEAT_DEBUG_LIGHT_TILES)
        {
            const float view_depth = SampleViewDepth(uv);
            LightTile tile = Lights_LoadTile_Uv(uv, view_depth);
            const float gradient = (tile.end - tile.start) / 8.0f;
            const float3 hsv = HsvToRgb(gradient, 1.0f, 0.25f + tile.cascade * 0.25f);
            color = lerp(color, hsv, 0.5f);
        }
    }
#endif

    pk_Image[coord] = float4(color, 1.0f);
}
