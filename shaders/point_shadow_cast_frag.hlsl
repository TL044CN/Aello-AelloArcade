struct PSInput
{
    float4 position : SV_POSITION;
    float3 worldPos : TEXCOORD0;
};

// Must match point_shadow_cast_vert.hlsl's declaration exactly - the engine only
// validates push-constant size across stages, not member-by-member, so both stages'
// declarations have to agree by construction.
[[vk::push_constant]]
cbuffer PointShadowPushConstants
{
    column_major float4x4 faceViewProj;
    float3 lightPosition;
};

// Writes linear distance from the light to this fragment, not raw device depth -
// hardware cubemap sampling picks a face and doesn't reconstruct per-face-relative
// depth across face boundaries, so the main pass needs a face-agnostic comparable
// value instead.
float4 main(PSInput input) : SV_TARGET
{
    float distance = length(input.worldPos - lightPosition);
    return float4(distance, 0.0, 0.0, 1.0);
}
