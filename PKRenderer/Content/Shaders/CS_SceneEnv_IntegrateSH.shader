
#pragma pk_program pass_any Compute IntegrateCs

#include "includes/Common.glsl"
#include "includes/SceneEnv.glsl"
#include "includes/Encoding.glsl"
#include "includes/SHL1.glsl"

#define TEXTURE_DIM float2(PK_SCENE_ENV_MIN_SIZE, PK_SCENE_ENV_MIN_SIZE)
#define SAMPLE_COUNT (PK_SCENE_ENV_MIN_SIZE * PK_SCENE_ENV_MIN_SIZE)
#define GROUP_SIZE 8u

groupshared float4 lds_SH_R[GROUP_SIZE * GROUP_SIZE];
groupshared float4 lds_SH_G[GROUP_SIZE * GROUP_SIZE];
groupshared float4 lds_SH_B[GROUP_SIZE * GROUP_SIZE];

uniform float pk_SceneEnv_Exposure;

[numthreads(GROUP_SIZE, GROUP_SIZE, 1u)]
void IntegrateCs(uint2 local_coord : SV_GroupThreadID, uint thread : SV_GroupIndex)
{
    const uint2 coord = local_coord * uint2(4u);

    float4 local_SH_R = 0.0f.xxxx;
    float4 local_SH_G = 0.0f.xxxx;
    float4 local_SH_B = 0.0f.xxxx;

    for (uint yy = 0u; yy < 4u; ++yy)
    for (uint xx = 0u; xx < 4u; ++xx)
    {
        const float2 uv = (coord + uint2(xx, yy) + 0.5f.xx) / TEXTURE_DIM;

        const float4 basis = SH_GetBasis(DecodeOctaUv(uv));
        const float3 radiance = pk_SceneEnv.SampleLevel(pk_SamplerBilinearMirror, uv, PK_SCENE_ENV_IBL_MAX_MIP).rgb * pk_SceneEnv_Exposure;

        local_SH_R += basis * radiance.r;
        local_SH_G += basis * radiance.g;
        local_SH_B += basis * radiance.b;
    }

    lds_SH_R[thread] = local_SH_R;
    lds_SH_G[thread] = local_SH_G;
    lds_SH_B[thread] = local_SH_B;

    GroupMemoryBarrierWithGroupSync();

    if ((thread & 0x9u) == 0u)
    {
        local_SH_R += lds_SH_R[thread + 0x01u];
        local_SH_R += lds_SH_R[thread + 0x08u];
        local_SH_R += lds_SH_R[thread + 0x09u];

        local_SH_G += lds_SH_G[thread + 0x01u];
        local_SH_G += lds_SH_G[thread + 0x08u];
        local_SH_G += lds_SH_G[thread + 0x09u];

        local_SH_B += lds_SH_B[thread + 0x01u];
        local_SH_B += lds_SH_B[thread + 0x08u];
        local_SH_B += lds_SH_B[thread + 0x09u];

        lds_SH_R[thread] = local_SH_R;
        lds_SH_G[thread] = local_SH_G;
        lds_SH_B[thread] = local_SH_B;
    }

    GroupMemoryBarrierWithGroupSync();

    if ((thread & 0x1Bu) == 0u)
    {
        local_SH_R += lds_SH_R[thread + 0x02u];
        local_SH_R += lds_SH_R[thread + 0x10u];
        local_SH_R += lds_SH_R[thread + 0x12u];

        local_SH_G += lds_SH_G[thread + 0x02u];
        local_SH_G += lds_SH_G[thread + 0x10u];
        local_SH_G += lds_SH_G[thread + 0x12u];

        local_SH_B += lds_SH_B[thread + 0x02u];
        local_SH_B += lds_SH_B[thread + 0x10u];
        local_SH_B += lds_SH_B[thread + 0x12u];

        lds_SH_R[thread] = local_SH_R;
        lds_SH_G[thread] = local_SH_G;
        lds_SH_B[thread] = local_SH_B;
    }

    GroupMemoryBarrierWithGroupSync();

    if (thread == 0u)
    {
        local_SH_R += lds_SH_R[thread + 0x04u];
        local_SH_R += lds_SH_R[thread + 0x20u];
        local_SH_R += lds_SH_R[thread + 0x24u];

        local_SH_G += lds_SH_G[thread + 0x04u];
        local_SH_G += lds_SH_G[thread + 0x20u];
        local_SH_G += lds_SH_G[thread + 0x24u];

        local_SH_B += lds_SH_B[thread + 0x04u];
        local_SH_B += lds_SH_B[thread + 0x20u];
        local_SH_B += lds_SH_B[thread + 0x24u];

        pk_SceneEnv_SH[0] = local_SH_R * PK_FOUR_PI / SAMPLE_COUNT;
        pk_SceneEnv_SH[1] = local_SH_G * PK_FOUR_PI / SAMPLE_COUNT;
        pk_SceneEnv_SH[2] = local_SH_B * PK_FOUR_PI / SAMPLE_COUNT;
    }
}