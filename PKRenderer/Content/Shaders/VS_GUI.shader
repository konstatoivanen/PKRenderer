
#pragma pk_blend_color pass_any Add SrcAlpha OneMinusSrcAlpha
#pragma pk_blend_alpha pass_any Add One OneMinusSrcAlpha
#pragma pk_ztest pass_any Off
#pragma pk_zwrite pass_any False
#pragma pk_cull pass_any Off
#pragma pk_program pass_any Vertex MainVs
#pragma pk_program pass_any Fragment MainFs

#include "includes/Common.glsl"

#define PK_GUI_SHADING_MODE_DEFAULT 0
#define PK_GUI_SHADING_MODE_FONT 1
#define PK_FONT_MSDF_UNIT 4.0f // keep upto date with definition in PKAsset.h

uniform StructuredBuffer<uint4> pk_GUI_Vertices;
uniform float4 pk_GUI_ScreenTransform;

struct Varyings
{
    float4 position : SV_Position;
    sample float2 texcoord : TEXCOORD0;
    sample float4 color : COLOR0;
    nointerpolation uint texture_index : TEXCOORD1;
    nointerpolation uint shading_mode : TEXCOORD2;
};

Varyings MainVs(uint vertex_id : SV_VulkanVertexID)
{
    const uint4 vertex_packed = pk_GUI_Vertices[vertex_id];

    int2 coord;
    coord.x = bitfieldExtract(int(vertex_packed.y), 0, 16);
    coord.y = bitfieldExtract(int(vertex_packed.y), 16, 16);

    float2 cs_pos = coord.xy;
    cs_pos *= pk_GUI_ScreenTransform.xy;
    cs_pos += pk_GUI_ScreenTransform.zw;

    Varyings output;
    output.position = float4(cs_pos, 0.0f, 1.0f);
    output.texcoord = unpackHalf2x16(vertex_packed.z);
    output.color = unpackUnorm4x8(vertex_packed.x);
    output.texture_index = bitfieldExtract(vertex_packed.w, 0, 16);
    output.shading_mode = bitfieldExtract(vertex_packed.w, 16, 16);
    return output;
}

float4 MainFs(Varyings input) : SV_Target0
{
    const float4 value = PK_GetDescriptor(Texture2D<float4>, input.texture_index).Sample(pk_SamplerBilinearRepeat, input.texcoord);
    float4 color = input.color;

    if (input.shading_mode == PK_GUI_SHADING_MODE_FONT)
    {
        const float sd_center = max(min(value.r, value.g), min(max(value.r, value.g), value.b)) - 0.5f;
        const float sd_subpx = ddx(sd_center) / 3.0f;
        const float3 sd_rgb = sd_center + float3(-sd_subpx, 0.0f, +sd_subpx);
        const float px_range = PK_FONT_MSDF_UNIT / length(fwidth(input.texcoord));
        const float3 px_mask = saturate(sd_rgb * px_range + 0.5f);
        color *= float4(px_mask, px_mask.g);
    }
    else
    {
        color *= value;
    }

    return color;
};
