struct VSInput
{
    float3 position : POSITION;
    float2 uv : TEXCOORD0;
    // Per-instance (binding=1, VK_VERTEX_INPUT_RATE_INSTANCE - see
    // PipelineDesc::withInstanceAttributeCount(3) at this shader's pipeline creation
    // site). Declared LAST, since instanceAttributeCount counts from the end of this
    // struct's reflected inputs.
    float3 instanceCenter : TEXCOORD1;
    float instanceSize : TEXCOORD2;
    float4 instanceColor : TEXCOORD3;
};

struct VSOutput
{
    float4 position : SV_POSITION;
    float2 uv : TEXCOORD0;
    float4 color : TEXCOORD1;
    float3 worldPos : TEXCOORD2;
};

// AELLO_PERFRAME_HAS_LIGHT_COUNT is only actually read by particle_lit_frag.hlsl, but
// CameraBuffer's layout must match across both stages of one pipeline, so this vertex
// stage defines it too even though it never reads lightCount itself.
#define AELLO_PERFRAME_HAS_LIGHT_COUNT
#include "Engine/PerFrame.hlsli"

// The mesh itself is a shared unit quad in LOCAL space, centered at the origin (see
// Aello::RParticleEmitter::buildBuffers()) - instanceSize scales it and
// instanceCenter translates it per-particle, which is what lets every live particle
// draw in ONE instanced call instead of one draw call per particle. A dead/inactive
// slot has instanceSize == 0, collapsing it to nothing before it's even rasterized.
VSOutput main(VSInput input)
{
    VSOutput output;
    float3 worldPosition = input.position * input.instanceSize + input.instanceCenter;
    output.position = mul(proj, mul(view, float4(worldPosition, 1.0)));
    output.uv = input.uv;
    output.color = input.instanceColor;
    output.worldPos = worldPosition;
    return output;
}
