#pragma once
#include "Common.glsl"

uniform StructuredBuffer<float3x4> pk_Instancing_Transforms;
uniform StructuredBuffer<uint4> pk_Instancing_Indices;
static float3x4 pk_ObjectToWorld;
static float pk_Instancing_UniformScale;
static uint pk_Instancing_Material;
static uint pk_Instancing_Transform;
static uint pk_Instancing_Submesh;
static uint pk_Instancing_Userdata;

#if defined(PK_INSTANCING_PROPERTY_STRUCT)
uniform StructuredBuffer<PK_INSTANCING_PROPERTY_STRUCT> pk_Instancing_Properties;
#define pk_Material pk_Instancing_Properties[pk_Instancing_Material]
#endif

void PK_INSTANCING_BROADCAST_LOCALS()
{
    pk_ObjectToWorld[0] = WaveReadLaneFirst(pk_ObjectToWorld[0]);
    pk_ObjectToWorld[1] = WaveReadLaneFirst(pk_ObjectToWorld[1]);
    pk_ObjectToWorld[2] = WaveReadLaneFirst(pk_ObjectToWorld[2]);
    pk_Instancing_UniformScale = WaveReadLaneFirst(pk_Instancing_UniformScale);
    pk_Instancing_Material = WaveReadLaneFirst(pk_Instancing_Material);
    pk_Instancing_Transform = WaveReadLaneFirst(pk_Instancing_Transform);
    pk_Instancing_Submesh = WaveReadLaneFirst(pk_Instancing_Submesh);
    pk_Instancing_Userdata = WaveReadLaneFirst(pk_Instancing_Userdata);
}

void PK_INSTANCING_ASSIGN_LOCALS(uint index)
{
    uint4 data = pk_Instancing_Indices[index];
    pk_Instancing_UniformScale = f16tof32(data.x >> 16u);
    pk_Instancing_Material = data.x & 0xFFFFu;
    pk_Instancing_Transform = data.y;
    pk_Instancing_Submesh = data.z;
    pk_Instancing_Userdata = data.w;
    pk_ObjectToWorld = pk_Instancing_Transforms[pk_Instancing_Transform];
}

#if defined(PK_INSTANCING_NO_FRAGMENT)
    #define PK_INSTANCING_VARYING_ID
    #define PK_INSTANCING_ASSIGN_VARYING_ID(vout, instanceId)
    #define PK_INSTANCING_ASSIGN_FRAGMENT_LOCALS(vout) 
#else
    #define PK_INSTANCING_VARYING_ID nointerpolation uint vs_INSTANCE_ID : PK_INSTANCE_ID;
    #define PK_INSTANCING_ASSIGN_VARYING_ID(vout, instanceId) vout.vs_INSTANCE_ID = instanceId
    #define PK_INSTANCING_ASSIGN_FRAGMENT_LOCALS(vout) PK_INSTANCING_ASSIGN_LOCALS(vout.vs_INSTANCE_ID)
#endif

float3 ObjectToWorldPos(const float3 pos) { return float4(pos, 1.0f) * pk_ObjectToWorld; }
float3 ObjectToWorldVec(const float3 vec) { return vec * float3x3(pk_ObjectToWorld); }
float3 ObjectToViewPos(const float3 pos) { return WorldToViewPos(ObjectToWorldPos(pos)); }
float3 ObjectToViewVec(const float3 vec) { return WorldToViewVec(ObjectToWorldVec(vec)); }
float4 ObjectToClipPos(const float3 pos) { return pk_View.WorldToClip * float4(ObjectToWorldPos(pos), 1.0f); }