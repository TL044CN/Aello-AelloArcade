struct VSInput
{
    float3 position : POSITION;
};

struct VSOutput
{
    float4 position : SV_POSITION;
    float3 worldPos : TEXCOORD0;
};

// Must match point_shadow_cast_frag.hlsl's declaration exactly.
[[vk::push_constant]]
cbuffer PointShadowPushConstants
{
    column_major float4x4 faceViewProj;
    float3 lightPosition;
    #include "Engine/PerObject.hlsli"
};

VSOutput main(VSInput input)
{
    VSOutput output;
    float3 worldPos = mul(worldMatrix, float4(input.position, 1.0)).xyz;
    output.position = mul(faceViewProj, float4(worldPos, 1.0));
    output.worldPos = worldPos;
    return output;
}
