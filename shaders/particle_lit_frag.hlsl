struct PSInput
{
    float4 position : SV_POSITION;
    float2 uv : TEXCOORD0;
    float4 color : TEXCOORD1;
    float3 worldPos : TEXCOORD2;
};

[[vk::binding(0, 1)]] Texture2D diffuseTexture : register(t0);
[[vk::binding(0, 1)]] SamplerState diffuseSampler : register(s0);

#define AELLO_PERFRAME_HAS_LIGHT_COUNT
#include "Engine/PerFrame.hlsli"

#define AELLO_LIGHTBUFFER_STRUCTURED
#define AELLO_LIGHTBUFFER_HAS_SHADOW_ARRAYS
#include "Engine/Light.hlsli"

#include "Engine/BillboardLighting.hlsli"

// Texture alpha times the per-instance color's own alpha (rather than either alone)
// gives the sprite's own soft/round edge (a square quad sampling a circular alpha
// falloff) AND the size/color-over-lifetime fade (see
// Aello::RParticleEmitter::writeInstanceData()) their combined intended effect -
// unchanged from particle_frag.hlsl, just multiplied by this fragment's own lighting.
float4 main(PSInput input) : SV_TARGET
{
    float4 sample = diffuseTexture.Sample(diffuseSampler, input.uv);

    float3 normal = billboardNormal();
    float3 lighting = accumulateBillboardPointLighting(input.worldPos, normal, float3(0.15, 0.15, 0.18));

    return float4(sample.rgb * input.color.rgb * lighting, sample.a * input.color.a);
}
