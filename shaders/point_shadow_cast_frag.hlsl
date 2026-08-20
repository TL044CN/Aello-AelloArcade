struct PSInput
{
    float4 position : SV_POSITION;
    float3 worldPos : TEXCOORD0;
};

// Must match point_shadow_cast_vert.hlsl's declaration exactly.
[[vk::push_constant]]
cbuffer PointShadowPushConstants
{
    column_major float4x4 faceViewProj;
    float3 lightPosition;
    #include "Engine/PerObject.hlsli"
};

// Writes linear distance from the light, not raw device depth - hardware
// cubemap sampling can't reconstruct per-face-relative depth.
float4 main(PSInput input) : SV_TARGET
{
    float distance = length(input.worldPos - lightPosition);
    return float4(distance, 0.0, 0.0, 1.0);
}
