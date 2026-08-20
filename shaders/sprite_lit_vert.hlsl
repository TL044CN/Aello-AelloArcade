struct VSInput
{
    float3 position : POSITION;
    float3 color : COLOR;
    float2 uv : TEXCOORD0;
    float glowIntensity : TEXCOORD1;
    // Raw [0,1] quad-local UV, always the unmapped corner pattern regardless
    // of which atlas region `uv` above samples - see fragment_shader.hlsl's
    // own comment on why shape/glow math needs this instead of `uv`.
    float2 localUV : TEXCOORD2;
};

struct VSOutput
{
    float4 position : SV_POSITION;
    float3 color : COLOR;
    float2 uv : TEXCOORD0;
    float glowIntensity : TEXCOORD1;
    float2 localUV : TEXCOORD2;
    // input.position is local-space (RSprite bakes a canonical local quad,
    // world placement comes from worldMatrix below) - the transformed
    // world-space result is passed through so sprite_lit_frag.hlsl can
    // compute per-pixel distance to each point light.
    float3 worldPos : TEXCOORD3;
};

// Must declare the identical CameraBuffer layout as sprite_lit_frag.hlsl.
#define AELLO_PERFRAME_HAS_LIGHT_COUNT
#include "Engine/PerFrame.hlsli"

[[vk::push_constant]]
cbuffer PerObjectConstants
{
    #include "Engine/PerObject.hlsli"
};

VSOutput main(VSInput input)
{
    VSOutput output;
    float3 worldPos = mul(worldMatrix, float4(input.position, 1.0)).xyz;
    output.position = mul(proj, mul(view, float4(worldPos, 1.0)));
    output.color = input.color;
    output.uv = input.uv;
    output.glowIntensity = input.glowIntensity;
    output.localUV = input.localUV;
    output.worldPos = worldPos;
    return output;
}
